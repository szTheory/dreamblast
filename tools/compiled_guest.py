#!/usr/bin/env python3
"""Bounded workspace-local sh-elf toolchain bootstrap for Phase 9."""
import argparse
import errno
import hashlib
import html
import json
import os
import platform
import re
import runpy
import shutil
import signal
import stat
import subprocess
import sys
import tarfile
import time
import urllib.request
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parent.parent
kill_owned_group = runpy.run_path(str(ROOT / "tools/verification.py"))["kill_owned_group"]
LOCK = ROOT / "tools/sh4-toolchain.json"
OWNER = ".dreamblast-bootstrap-root.json"
MAX_LOG = 24 * 1024 * 1024
POLL = 0.5


class Stop(Exception):
    pass


def write_json(path, data):
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n")
    tmp.replace(path)


def strict_json(path):
    def pairs(items):
        out = {}
        for k, v in items:
            if k in out:
                raise Stop(f"duplicate JSON key: {k}")
            out[k] = v
        return out
    fd = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    with os.fdopen(fd, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Stop('non-regular JSON input')
        payload = stream.read(65537)
    if len(payload) > 65536:
        raise Stop('JSON byte bound exceeded')
    return json.loads(payload.decode('utf-8'), object_pairs_hook=pairs,
                      parse_constant=lambda value: (_ for _ in ()).throw(Stop('invalid JSON number')))


def validate_lock(lock):
    def keys(value, allowed):
        if not isinstance(value, dict) or set(value) != set(allowed):
            raise Stop('unexpected lock key inventory')
    keys(lock, ('schema','target','scratch_root','budget','archives','configure','guest'))
    if type(lock['schema']) is not int or lock['schema'] != 1 or lock['target'] != 'sh-elf' or lock['scratch_root'] != 'build-phase9':
        raise Stop('unsupported lock schema/target/root')
    expected={'make_jobs':2,'scratch_bytes':12884901888,'elapsed_seconds':5400}
    keys(lock['budget'], expected)
    if lock['budget'] != expected or any(type(v) is not int for v in lock['budget'].values()):
        raise Stop('fixed resource limits differ')
    keys(lock['archives'], ('gcc','binutils'))
    for name, spec in lock['archives'].items():
        keys(spec, ('version','filename','url','metadata_url','checksum_algorithm','checksum','max_archive_bytes','max_expanded_bytes'))
        algorithm=spec['checksum_algorithm']
        if algorithm not in ('sha256','sha512') or not isinstance(spec['checksum'],str) or not re.fullmatch('[0-9a-f]{'+str(64 if algorithm=='sha256' else 128)+'}',spec['checksum']):
            raise Stop('invalid archive checksum')
        origin='https://gcc.gnu.org/' if name=='gcc' else 'https://sourceware.org/'
        if any(not isinstance(spec[k],str) or not spec[k].startswith(origin) for k in ('url','metadata_url')):
            raise Stop('unsupported archive origin')
        for k,cap in (('max_archive_bytes',188743680),('max_expanded_bytes',6442450944)):
            if type(spec[k]) is not int or not 0 < spec[k] <= cap:
                raise Stop('archive bound invalid')
        if not isinstance(spec['filename'],str) or Path(spec['filename']).name != spec['filename']:
            raise Stop('unsafe archive name')
    keys(lock['configure'], ('binutils','gcc','binutils_build_targets','gcc_build_targets'))
    for name, values in lock['configure'].items():
        if not isinstance(values,list) or any(not isinstance(v,str) or len(v)>512 for v in values):
            raise Stop('invalid configure arguments')
    if lock['configure']['binutils_build_targets']!=['all','install'] or lock['configure']['gcc_build_targets']!=['all-gcc','install-gcc']:
        raise Stop('unsupported build targets')
    for name in ('binutils','gcc'):
        if '--target=sh-elf' not in lock['configure'][name] or '--prefix={prefix}' not in lock['configure'][name]:
            raise Stop('configure target/prefix missing')
    keys(lock['guest'], ('source','linker_script','load_address','entry_address','max_image_bytes','descriptor_address','response_address','bss_address','cflags','link_flags'))


def validate_budget(budget, now=None):
    if not isinstance(budget,dict) or set(budget) != {'started_epoch','deadline_epoch','duration_seconds','make_jobs','scratch_bytes'}:
        raise Stop('persisted budget fields invalid')
    if any(type(budget[k]) is not int for k in ('duration_seconds','make_jobs','scratch_bytes')) or (
        budget['make_jobs']!=2 or budget['scratch_bytes']!=12884901888 or budget['duration_seconds']!=5400):
        raise Stop('persisted budget differs from original caps; renewal refused')
    start,end=budget['started_epoch'],budget['deadline_epoch']
    if type(start) not in (int,float) or type(end) not in (int,float) or not (
        0 < start <= (time.time() if now is None else now) and end-start == 5400):
        raise Stop('persisted original deadline invalid; renewal refused')


def tree_bytes(root):
    total = 0
    def onerror(error):
        if error.errno != errno.ENOENT:
            raise error
    for base, dirs, files in os.walk(root, followlinks=False, onerror=onerror):
        for name in dirs + files:
            p = Path(base) / name
            try:
                st = p.lstat()
            except FileNotFoundError:
                continue
            if p.is_symlink():
                try:
                    target = p.resolve(strict=False)
                except FileNotFoundError:
                    continue
                if os.path.commonpath([str(root.resolve()), str(target)]) != str(root.resolve()):
                    raise Stop(f"symlink escapes owned scratch: {p.relative_to(root)}")
                total += st.st_size
        for name in files:
            p = Path(base) / name
            if not p.is_symlink():
                try:
                    total += p.lstat().st_size
                except FileNotFoundError:
                    continue
    return total


def digest(path, algorithm):
    h = hashlib.new(algorithm)
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def check_deadline(state):
    now = time.time()
    if now >= state["deadline_epoch"]:
        raise Stop("cumulative 5400-second deadline exhausted")


def check_budget(state):
    check_deadline(state)
    now = time.time()
    used = tree_bytes(state["root"])
    if used > state["scratch_bytes"]:
        raise Stop(f"actual scratch exceeds cap: {used} > {state['scratch_bytes']} bytes")
    free = shutil.disk_usage(state["root"]).free
    if free < 256 * 1024 * 1024:
        raise Stop(f"less than 256 MiB filesystem space remains: {free} bytes")
    state["observed_scratch_bytes"] = max(state.get("observed_scratch_bytes", 0), used)
    state["elapsed_seconds"] = int(now - state["started_epoch"])
    write_json(state["result_path"], state["result"])


def fetch(url, destination, max_bytes, state):
    if not url.startswith("https://"):
        raise Stop(f"refusing non-HTTPS URL: {url}")
    if destination.is_symlink():
        raise Stop(f"refusing symlink download destination: {destination.name}")
    if destination.exists():
        if destination.stat().st_size > max_bytes:
            raise Stop(f"existing file exceeds limit: {destination.name}")
        return
    part = destination.with_suffix(destination.suffix + ".part")
    request = urllib.request.Request(url, headers={"User-Agent": "Dreamblast-local-bootstrap/1"})
    baseline = tree_bytes(state["root"])
    if baseline + max_bytes > state["scratch_bytes"]:
        raise Stop(f"download could exceed remaining scratch cap: {destination.name}")
    last_measure = time.monotonic()
    with urllib.request.urlopen(request, timeout=min(20, max(1, int(state["deadline_epoch"] - time.time())))) as r:
        if not r.geturl().startswith("https://"):
            raise Stop("HTTPS source redirected to a non-HTTPS URL")
        length = r.headers.get("Content-Length")
        if length and int(length) > max_bytes:
            raise Stop(f"server advertised oversized download ({length} bytes)")
        size = 0
        with part.open("wb") as out:
            while True:
                check_deadline(state)
                if time.monotonic() - last_measure >= 5:
                    check_budget(state)
                    last_measure = time.monotonic()
                chunk = r.read(1024 * 1024)
                if not chunk:
                    break
                size += len(chunk)
                if size > max_bytes:
                    raise Stop(f"download exceeds {max_bytes} bytes")
                if baseline + size > state["scratch_bytes"]:
                    raise Stop("scratch cap would be exceeded by download")
                out.write(chunk)
    part.replace(destination)


def metadata_pin(archive, state):
    meta = archive["metadata_url"]
    name = archive["filename"]
    scratch = state["root"] / "archives" / (name + ".metadata")
    fetch(meta, scratch, 2 * 1024 * 1024, state)
    text = html.unescape(re.sub(r"<[^>]*>", " ", scratch.read_text(errors="replace")))
    text = re.sub(r"(?m)^[ \t]*>[ \t]*", "", text)
    matches = re.findall(r"\b([0-9a-fA-F]{64}|[0-9a-fA-F]{128})\s+\*?" + re.escape(name) + r"\b", text)
    if archive["checksum"].lower() not in [m.lower() for m in matches]:
        raise Stop(f"official metadata does not confirm pinned digest for {name}")
    return {"url": meta, "filename": name, "algorithm": archive["checksum_algorithm"], "digest": archive["checksum"], "verified": True}


def source_tree_digest(root):
    h = hashlib.sha256()
    for base, dirs, files in os.walk(root, followlinks=False):
        dirs.sort(); files.sort()
        for name in dirs + files:
            p = Path(base) / name
            if p.is_symlink():
                raise Stop(f"symlink in source tree: {p.name}")
        for name in files:
            p = Path(base) / name
            h.update(p.relative_to(root).as_posix().encode() + b"\0")
            h.update(str(p.stat().st_size).encode() + b"\0")
            h.update(bytes.fromhex(digest(p, "sha256")))
    return h.hexdigest()


def verified_source(root, key, archive_digest):
    record_file = root / "sources" / ".verified-sources.json"
    if not record_file.exists():
        return None
    record = strict_json(record_file).get(key)
    if not record:
        return None
    rel = record.get("path", "")
    if not rel or Path(rel).name != rel or rel.startswith("."):
        raise Stop(f"invalid persisted source path for {key}")
    src = root / "sources" / rel
    if src.is_symlink() or not src.is_dir() or record.get("archive_sha256") != archive_digest:
        raise Stop(f"persisted source identity invalid for {key}")
    if source_tree_digest(src) != record.get("tree_sha256"):
        raise Stop(f"persisted extracted source changed for {key}")
    return src, record


def safe_extract(archive_path, dest, expected_top, expanded_limit, state):
    seen, total = set(), 0
    with tarfile.open(archive_path, "r:*") as tf:
        members = tf.getmembers()
        if len(members) > 1_000_000:
            raise Stop("archive member count exceeds one million")
        for m in members:
            p = PurePosixPath(m.name)
            if p.is_absolute() or not p.parts or ".." in p.parts or "\\" in m.name or p.parts[0] != expected_top:
                raise Stop(f"unsafe archive path: {m.name!r}")
            if m.name in seen:
                raise Stop(f"duplicate archive path: {m.name}")
            seen.add(m.name)
            if not (m.isdir() or m.isfile()):
                raise Stop(f"unsupported archive member type: {m.name}")
            if m.size < 0:
                raise Stop(f"negative member size: {m.name}")
            total += m.size
            if total > expanded_limit:
                raise Stop(f"archive expanded size exceeds {expanded_limit} bytes")
        baseline = tree_bytes(state["root"])
        if baseline + total > state["scratch_bytes"]:
            raise Stop(f"extraction would exceed remaining scratch cap: {dest.name}")
        if dest.exists() or dest.is_symlink():
            raise Stop(f"refusing to overwrite extracted source: {dest.name}")
        dest.mkdir()
        last_measure = time.monotonic()
        written = 0
        for m in members:
            check_deadline(state)
            if time.monotonic() - last_measure >= 5:
                check_budget(state)
                last_measure = time.monotonic()
            rel = PurePosixPath(m.name).parts[1:]
            target = dest.joinpath(*rel)
            if m.isdir():
                target.mkdir(parents=True, exist_ok=True)
                continue
            written += m.size
            if baseline + written > state["scratch_bytes"]:
                raise Stop(f"scratch cap would be exceeded by member {m.name}")
            target.parent.mkdir(parents=True, exist_ok=True)
            if any(p.is_symlink() for p in [target.parent, *target.parent.parents] if p == dest or dest in p.parents):
                raise Stop(f"symlink in extraction path: {m.name}")
            source = tf.extractfile(m)
            if source is None:
                raise Stop(f"cannot read archive member: {m.name}")
            with source, target.open("xb") as out:
                shutil.copyfileobj(source, out, 1024 * 1024)
            if target.stat().st_size != m.size:
                raise Stop(f"truncated extraction member: {m.name}")
            target.chmod(0o755 if m.mode & 0o111 else 0o644)
        check_budget(state)
        if not (dest / "configure").is_file():
            raise Stop(f"expected configure script missing in {expected_top}")
    return total


def process_rss(pgid):
    try:
        p = subprocess.run(["ps", "-axo", "rss=,pgid="], capture_output=True, text=True, timeout=2, check=False)
        return sum(int(cols[0]) for line in p.stdout.splitlines() if len(cols := line.split()) == 2 and cols[1] == str(pgid)) * 1024
    except (OSError, ValueError, subprocess.TimeoutExpired):
        return 0


def run_child(name, argv, cwd, state, env):
    identity = state.get("stage_identity")
    for prior in state["result"].get("stages", []):
        if prior.get("name") == name and prior.get("exit_code") == 0 and prior.get("argv") == argv and prior.get("cwd") == str(cwd.relative_to(ROOT)) and prior.get("identity") == identity:
            return prior
    check_budget(state)
    log = state["root"] / "logs" / f"{name}.log"
    attempt = 2
    while log.exists():
        log = state["root"] / "logs" / f"{name}.attempt-{attempt}.log"
        attempt += 1
    start = time.monotonic()
    last_measure = time.monotonic()
    time_tool = Path("/usr/bin/time")
    rss_available = state["result"]["host"].get("peak_rss_measurement_available", False)
    measured_argv = [str(time_tool), "-l", *argv] if rss_available else argv
    with log.open("wb") as out:
        proc = subprocess.Popen(measured_argv, cwd=cwd, env=env, stdout=out, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            while proc.poll() is None:
                time.sleep(POLL)
                check_deadline(state)
                if time.monotonic() - last_measure >= 5:
                    check_budget(state)
                    last_measure = time.monotonic()
                if time.time() >= state["deadline_epoch"]:
                    raise Stop(f"cumulative deadline exhausted in {name}")
                if log.stat().st_size > MAX_LOG:
                    raise Stop(f"retained log cap exceeded in {name}")
        except BaseException:
            try:
                os.killpg(proc.pid, signal.SIGTERM)
            except (ProcessLookupError, PermissionError):
                pass  # EPERM: perhaps only unreaped members; SIGKILL decides.
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                pass
            # A leader can exit on SIGTERM while its descendants ignore it.
            kill_owned_group(proc)
            proc.wait()
            raise
        elapsed = round(time.monotonic() - start, 2)
    try:
        log_tail = log.read_text(errors="replace")[-8192:]
    except OSError:
        log_tail = ""
    rss_match = re.search(r"maximum resident set size\s+(\d+)", log_tail) if rss_available else None
    record = {"argv": argv, "identity": identity, "measurement_wrapper": measured_argv[:2] if measured_argv != argv else None, "cwd": str(cwd.relative_to(ROOT)), "exit_code": proc.returncode, "elapsed_seconds": elapsed, "peak_rss_bytes_observed": int(rss_match.group(1)) if rss_match else None, "peak_rss_status": "measured by /usr/bin/time -l" if rss_match else "unavailable", "log": str(log.relative_to(ROOT)), "log_bytes": log.stat().st_size}
    state["result"].setdefault("stages", []).append({"name": name, **record})
    write_json(state["result_path"], state["result"])
    check_budget(state)
    if proc.returncode:
        raise Stop(f"{name} failed with exit code {proc.returncode}; see {record['log']}")


def host_facts():
    def version(argv):
        try:
            return subprocess.run(argv, capture_output=True, text=True, timeout=5, check=False).stdout.splitlines()[0]
        except (OSError, subprocess.TimeoutExpired, IndexError):
            return "unavailable"
    facts = {"os": platform.platform(), "architecture": platform.machine(), "python": sys.version.split()[0], "clang": shutil.which("clang"), "clang_version": version(["clang", "--version"]), "clangxx": shutil.which("clang++"), "clangxx_version": version(["clang++", "--version"]), "make": shutil.which("make"), "make_version": version(["make", "--version"])}
    time_tool = Path("/usr/bin/time")
    try:
        measured = subprocess.run([str(time_tool), "-l", "/usr/bin/true"], capture_output=True, text=True, timeout=5, check=False) if time_tool.is_file() and platform.system() == "Darwin" else None
        facts["peak_rss_measurement_available"] = bool(measured and measured.returncode == 0 and re.search(r"maximum resident set size\s+\d+", measured.stdout + measured.stderr))
    except (OSError, subprocess.TimeoutExpired):
        facts["peak_rss_measurement_available"] = False
    if not facts["peak_rss_measurement_available"]:
        facts["peak_rss_note"] = "unavailable in sandbox: ps is denied and /usr/bin/time -l could not report resource usage"
    if not facts["clang"] or not facts["clangxx"] or not facts["make"]:
        raise Stop("existing Clang C/C++ drivers and make are required")
    for key, path in (("gmp", Path("/opt/homebrew/opt/gmp")), ("mpfr", Path("/opt/homebrew/opt/mpfr")), ("mpc", Path("/opt/homebrew/opt/libmpc"))):
        if not path.is_dir():
            raise Stop(f"required read-only host prerequisite missing: {path}")
        facts[key] = {"prefix": str(path.resolve()), "version": version(["pkg-config", "--modversion", {"gmp":"gmp", "mpfr":"mpfr", "mpc":"mpc"}[key]])}
        header = path / "include" / {"gmp":"gmp.h", "mpfr":"mpfr.h", "mpc":"mpc.h"}[key]
        lib = next(iter((path / "lib").glob("lib" + key + ".dylib")), None)
        if not header.is_file() or lib is None:
            raise Stop(f"header or dylib missing for {key}")
        facts[key].update({"header_sha256": digest(header, "sha256"), "library_sha256": digest(lib, "sha256"), "header": str(header), "library": str(lib)})
    return facts


def bootstrap(scratch):
    lock = strict_json(LOCK)
    validate_lock(lock)
    if lock.get("schema") != 1 or scratch != lock.get("scratch_root") or Path(scratch).name != scratch:
        raise Stop("lock schema or scratch argument is invalid")
    root = ROOT / scratch
    if root.is_symlink() or (root.exists() and not root.is_dir()):
        raise Stop("scratch root must be a real workspace directory")
    if os.path.commonpath([str(ROOT), str(root.resolve())]) != str(ROOT):
        raise Stop("scratch root resolves outside the workspace")
    ignored = subprocess.run(["git", "check-ignore", "-q", scratch + "/bootstrap.json"], cwd=ROOT, check=False).returncode == 0
    if not ignored:
        raise Stop("scratch root is not git-ignored")
    if root.exists():
        marker = root / OWNER
        if marker.is_symlink() or not marker.is_file() or strict_json(marker).get("schema") != 1:
            raise Stop("existing scratch root is not marked as owned by this bootstrap")
        allowed = {OWNER, "archives", "sources", "build", "prefix", "logs", "bootstrap-budget.json", "bootstrap.json",
                   "guest", "consumers", "probes", "toolchain-attestation.json", "consumer-installed.json", "consumer-relocated.json",
                   "package-controls.json", "compiled-controls.json", "compiled-positive.json"}
        unknown = {p.name for p in root.iterdir()} - allowed
        if unknown:
            raise Stop(f"foreign/unrecognized scratch entries: {sorted(unknown)}")
    else:
        root.mkdir()
        write_json(root / OWNER, {"schema": 1, "owner": "tools/compiled_guest.py", "scratch_root": scratch})
    for name in ("archives", "sources", "build", "prefix", "logs"):
        d = root / name
        if d.exists() and d.is_symlink():
            raise Stop(f"scratch child is a symlink: {name}")
        d.mkdir(exist_ok=True)
    budget_path, result_path = root / "bootstrap-budget.json", root / "bootstrap.json"
    cap = lock["budget"]
    if budget_path.exists():
        budget = strict_json(budget_path)
        validate_budget(budget)
        if result_path.exists() and strict_json(result_path).get('caps') != budget:
            raise Stop('persisted deadline differs from retained original; renewal refused')
    else:
        started = time.time()
        budget = {"started_epoch": started, "deadline_epoch": started + cap["elapsed_seconds"], "duration_seconds": cap["elapsed_seconds"], "make_jobs": cap["make_jobs"], "scratch_bytes": cap["scratch_bytes"]}
        write_json(budget_path, budget)
    previous = strict_json(result_path) if result_path.exists() else {}
    history = previous.get("attempts", [])
    if previous.get("attempt") and not any(a.get("attempt") == previous["attempt"] for a in history):
        history = history + [{"attempt": previous["attempt"], "status": previous.get("status"), "failure": previous.get("failure"), "elapsed_seconds": previous.get("elapsed_seconds"), "stages": previous.get("stages", [])}]
    attempt = max([a.get("attempt", 0) for a in history] + [previous.get("attempt", 0)]) + 1
    lock_sha256 = digest(LOCK, "sha256")
    source_records_file = root / "sources" / ".verified-sources.json"
    source_records = strict_json(source_records_file) if source_records_file.exists() and not source_records_file.is_symlink() else {}
    prior_stages = []
    if previous.get("lock_sha256") == lock_sha256:
        for old_stage in previous.get("stages", []):
            key = old_stage.get("name", "").split("-", 1)[0]
            source_identity = source_records.get(key)
            if old_stage.get("exit_code") == 0 and source_identity:
                identity = {"lock_sha256": lock_sha256, "source_archive_sha256": source_identity["archive_sha256"], "source_tree_sha256": source_identity["tree_sha256"]}
                prior_stages.append({**old_stage, "identity": identity})
    result = {"status": "running", "attempt": attempt, "attempts": history, "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(budget["started_epoch"])), "deadline_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(budget["deadline_epoch"])), "caps": budget, "pins": {}, "stages": prior_stages, "host": host_facts(), "lock_sha256": digest(LOCK, "sha256")}
    state = {**budget, "root": root, "result_path": result_path, "result": result, "observed_scratch_bytes": 0}
    write_json(result_path, result)
    try:
        for key, archive in lock["archives"].items():
            result["pins"][key] = metadata_pin(archive, state)
            write_json(result_path, result)
        env = os.environ.copy()
        env.update({"CC": result["host"]["clang"], "CXX": result["host"]["clangxx"], "MAKEINFO": "true"})
        prefix = root / "prefix"
        for key in ("binutils", "gcc"):
            spec = lock["archives"][key]
            archive_path = root / "archives" / spec["filename"]
            fetch(spec["url"], archive_path, spec["max_archive_bytes"], state)
            if digest(archive_path, spec["checksum_algorithm"]) != spec["checksum"].lower():
                raise Stop(f"archive digest mismatch: {spec['filename']}")
            extracted = verified_source(root, key, spec["checksum"].lower())
            if extracted:
                src, source_record = extracted
                expanded = source_record["expanded_bytes"]
            else:
                stem = spec["filename"].removesuffix(".tar.bz2").removesuffix(".tar.xz")
                base_name = key if not (root / "sources" / key).exists() else key + "-verified"
                name, suffix = base_name, 2
                while (root / "sources" / name).exists() or (root / "sources" / name).is_symlink():
                    name = f"{base_name}-{suffix}"; suffix += 1
                src = root / "sources" / name
                expanded = safe_extract(archive_path, src, stem, spec["max_expanded_bytes"], state)
                source_record = {"path": name, "archive_sha256": spec["checksum"].lower(), "tree_sha256": source_tree_digest(src), "expanded_bytes": expanded}
                source_file = root / "sources" / ".verified-sources.json"
                source_records = strict_json(source_file) if source_file.exists() else {}
                source_records[key] = source_record
                write_json(source_file, source_records)
            state["stage_identity"] = {"lock_sha256": result["lock_sha256"], "source_archive_sha256": source_record["archive_sha256"], "source_tree_sha256": source_record["tree_sha256"]}
            result.setdefault("extractions", []).append({"archive": spec["filename"], "expanded_bytes": expanded, "source_path": str(src.relative_to(ROOT)), "source_tree_sha256": source_record["tree_sha256"], "digest_verified": True})
            write_json(result_path, result)
            build = root / "build" / key
            build.mkdir(exist_ok=True)
            args = lock["configure"][key]
            replacements = {"{prefix}": str(prefix), "{gmp}": result["host"]["gmp"]["prefix"], "{mpfr}": result["host"]["mpfr"]["prefix"], "{mpc}": result["host"]["mpc"]["prefix"]}
            argv = [str(src / "configure")] + [next((a.replace(token, value) for token, value in replacements.items() if token in a), a) for a in args]
            run_child(key + "-configure", argv, build, state, env)
            targets = lock["configure"][key + "_build_targets"]
            for target in targets:
                make_env = env.copy()
                if key == "gcc":
                    make_env["PATH"] = str(prefix / "bin") + os.pathsep + make_env.get("PATH", "")
                run_child(key + "-make-" + target, ["make", "-j2", target], build, state, make_env)
        result["status"] = "complete"
        result["tools"] = {name: {"path": str(p), "version": subprocess.run([str(p), "--version"], capture_output=True, text=True, timeout=5).stdout.splitlines()[0]} for name, p in (("as", prefix / "bin/sh-elf-as"), ("ld", prefix / "bin/sh-elf-ld"), ("gcc", prefix / "bin/sh-elf-gcc"))}
        if any(not (prefix / "bin" / name).is_file() for name in ("sh-elf-as", "sh-elf-ld", "sh-elf-gcc")):
            raise Stop("expected installed sh-elf tools are missing")
    except BaseException as e:
        result["status"] = "failed"
        result["failure"] = f"{type(e).__name__}: {e}"
        raise
    finally:
        result["elapsed_seconds"] = round(time.time() - budget["started_epoch"], 2)
        result["observed_scratch_bytes"] = tree_bytes(root)
        summary = {"attempt": attempt, "status": result["status"], "failure": result.get("failure"), "elapsed_seconds": result["elapsed_seconds"], "stages": result.get("stages", [])}
        result["attempts"] = result.get("attempts", []) + [summary]
        write_json(result_path, result)


def main():
    if len(sys.argv) > 1 and sys.argv[1] != 'bootstrap':
        return subprocess.call([sys.executable, '-I', str(ROOT / 'tools/compiled_artifact.py'), *sys.argv[1:]])
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="action", required=True)
    b = sub.add_parser("bootstrap", help="build only local Binutils and C-only sh-elf GCC")
    b.add_argument("--scratch", default="build-phase9")
    args = p.parse_args()
    if args.action == "bootstrap":
        try:
            bootstrap(args.scratch)
        except BaseException as e:
            print(f"bootstrap failed: {type(e).__name__}: {e}", file=sys.stderr)
            return 1
        print(f"bootstrap complete; evidence: {args.scratch}/bootstrap.json")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
