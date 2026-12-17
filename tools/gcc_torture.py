#!/usr/bin/env python3
"""Run one bounded GCC torture test through the Dreamblast program profile.

This lane reads a pinned GCC release archive as data. It never invokes GCC's
testsuite machinery, downloads files, or retains upstream source or guest images
outside an ignored task scratch directory.
"""
import argparse
import ast
from concurrent.futures import ThreadPoolExecutor, as_completed
import fnmatch
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import runpy
import selectors
import signal
import stat
import subprocess
import sys
import tarfile
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parent.parent
LOCK = ROOT / "tools/sh4-toolchain.json"
ARCHIVE_BYTES = 107200820
MAX_SOURCE_BYTES = 4 * 1024 * 1024
MAX_INCLUDE_COUNT = 64
MAX_SOURCE_SET_BYTES = 4 * 1024 * 1024
MAX_ARCHIVE_SOURCE_CACHE_BYTES = 128 * 1024 * 1024
MAX_ARCHIVE_SOURCE_CACHE_FILES = 80000
MAX_TAR_MEMBERS = 200000
MAX_OUTPUT_BYTES = 1024 * 1024
RUNNER_OUTPUT_BYTES = 16384
CHILD_TIMEOUT = 30
BASE_GUEST_BUDGET = 100_000_000
MAX_TIMEOUT_FACTOR = 8
MAX_GUEST_BUDGET = BASE_GUEST_BUDGET * MAX_TIMEOUT_FACTOR
MAX_CHUNK = 1_000_000
FIRST_CHUNK = 65536
REPEAT_CHUNK = 262144
MAX_WORKERS = 8
STACK_BYTES = 65536
PROGRAM_PROFILE = "dreamcast-direct-load-program"
LOAD_ADDRESS = 0x8C010000
PROGRAM_EXIT = 0xFFFFFFF0
EXIT_TAG = 0x45
ABORT_TAG = 0x46
EXIT_NAME = "20000121-1.c"
CONSTRUCTOR_NAME = "20001229-1.c"
EXECUTE_SUFFIX = "gcc/testsuite/gcc.c-torture/execute"
TESTSUITE_SUFFIX = "gcc/testsuite"
ROOT_NAME = "gcc-16.2.0"
STOP_NAMES = {
    0: "budget", 1: "unsupported_opcode", 2: "fetch_fault", 3: "store_fault",
    4: "load_fault", 5: "illegal_slot", 6: "maple_fault", 7: "aica_fault",
    8: "program_return", 9: "serial_full", 10: "bios_vector",
}


class Refusal(Exception):
    def __init__(self, reason, detail=""):
        self.reason = reason
        self.detail = detail[:240]
        super().__init__(reason + (": " + self.detail if self.detail else ""))


def absolute(path):
    value = Path(path)
    return value if value.is_absolute() else ROOT / value


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def bounded_read(path, cap, label):
    try:
        fd = os.open(path, os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0))
    except OSError as error:
        raise Refusal("missing_" + label) from error
    with os.fdopen(fd, "rb") as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal("unsafe_" + label, "not a regular file")
        data = stream.read(cap + 1)
    if len(data) > cap:
        raise Refusal("oversize_" + label)
    return data


def strict_json_bytes(data, label):
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise Refusal("bad_" + label, "duplicate JSON key")
            result[key] = value
        return result

    try:
        return json.loads(data.decode("utf-8"), object_pairs_hook=pairs,
                          parse_constant=lambda _: (_ for _ in ()).throw(Refusal("bad_" + label, "invalid number")))
    except (UnicodeError, json.JSONDecodeError) as error:
        raise Refusal("bad_" + label, "invalid JSON") from error


def load_lock():
    value = strict_json_bytes(bounded_read(LOCK, 65536, "lock"), "lock")
    try:
        gcc = value["archives"]["gcc"]
        if (value["schema"] != 1 or value["target"] != "sh-elf" or gcc["version"] != "16.2.0"
                or gcc["filename"] != "gcc-16.2.0.tar.xz" or gcc["checksum_algorithm"] != "sha512"
                or not re.fullmatch(r"[0-9a-f]{128}", gcc["checksum"])):
            raise Refusal("invalid_lock", "GCC archive contract differs")
    except (KeyError, TypeError) as error:
        raise Refusal("invalid_lock", "GCC archive contract is incomplete") from error
    return value, gcc


def scratch_root(value):
    path = absolute(value)
    if path.is_symlink():
        raise Refusal("unsafe_scratch", "scratch root is a link")
    resolved = path.resolve()
    allowed = (ROOT / "build-p18").resolve()
    if resolved != allowed and allowed not in resolved.parents:
        raise Refusal("unsafe_scratch", "scratch must stay under ignored build-p18")
    if not (ROOT / "build-p18").exists():
        raise Refusal("unsafe_scratch", "build-p18 is missing")
    resolved.mkdir(parents=True, exist_ok=True)
    return resolved


def archive_path(value, spec):
    path = absolute(value)
    expected = (ROOT / "build-phase9/archives" / spec["filename"]).resolve()
    if path.is_symlink() or path.resolve() != expected:
        raise Refusal("untrusted_archive_path", "only the retained locked archive is admitted")
    return path


def verify_archive(path, spec):
    try:
        fd = os.open(path, os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0))
    except OSError as error:
        raise Refusal("missing_archive") from error
    digest = hashlib.sha512()
    size = 0
    with os.fdopen(fd, "rb") as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal("unsafe_archive", "not a regular file")
        while True:
            block = stream.read(1024 * 1024)
            if not block:
                break
            size += len(block)
            if size > spec["max_archive_bytes"]:
                raise Refusal("oversize_archive")
            digest.update(block)
    if size != ARCHIVE_BYTES:
        raise Refusal("archive_size_mismatch", str(size))
    if digest.hexdigest() != spec["checksum"]:
        raise Refusal("archive_sha512_mismatch")
    return {"name": spec["filename"], "bytes": size, "sha512": digest.hexdigest()}


def safe_archive_index(archive, expanded_cap):
    try:
        tar = tarfile.open(archive, "r:xz")
        members = tar.getmembers()
    except (OSError, tarfile.TarError) as error:
        raise Refusal("invalid_archive", "tar metadata could not be read") from error
    try:
        if not members or len(members) > MAX_TAR_MEMBERS:
            raise Refusal("invalid_archive", "unexpected member count")
        index = {}
        expanded = 0
        for member in members:
            raw = member.name
            path = PurePosixPath(raw)
            parts = path.parts
            if (not raw or "\\" in raw or "\x00" in raw or path.is_absolute() or ".." in parts
                    or not parts or parts[0] != ROOT_NAME):
                raise Refusal("unsafe_archive_member", "path is outside the pinned source root")
            normalized = "/".join(parts)
            if normalized in index:
                raise Refusal("duplicate_archive_member", normalized[-120:])
            if not (member.isdir() or member.isfile()) or member.size < 0:
                raise Refusal("unsafe_archive_member", "non-regular member")
            expanded += member.size
            if expanded > expanded_cap:
                raise Refusal("archive_expansion_bound")
            index[normalized] = member
        expected_prefix = ROOT_NAME + "/" + EXECUTE_SUFFIX + "/"
        if not any(name.startswith(expected_prefix) and name.endswith(".c") for name in index):
            raise Refusal("unexpected_archive_layout", "execute tests are missing")
        member_count = len(members)
        members.clear()
        return tar, member_count, index, expanded
    except BaseException:
        tar.close()
        raise


def toolchain_admission(value):
    root = absolute(value)
    expected = (ROOT / "build-phase9").resolve()
    if root.is_symlink() or root.resolve() != expected:
        raise Refusal("unadmitted_toolchain", "only the retained build-phase9 toolchain is allowed")
    try:
        module = runpy.run_path(str(ROOT / "tools/compiled_artifact.py"))
        tools = module["tool_id"](root.resolve(), timeout=CHILD_TIMEOUT)
    except Exception as error:
        if isinstance(error, Refusal):
            raise
        raise Refusal("unadmitted_toolchain", type(error).__name__) from error
    required = ("gcc", "as", "ld", "objcopy", "nm")
    if any(name not in tools or not re.fullmatch(r"[0-9a-f]{64}", tools[name].get("sha256", ""))
           for name in required):
        raise Refusal("unadmitted_toolchain", "required tool identities are incomplete")
    paths = {}
    for name in required:
        executable = root / "prefix/bin" / ("sh-elf-" + name)
        resolved = executable.resolve()
        if executable.is_symlink() and not resolved.is_relative_to(root.resolve() / "prefix"):
            raise Refusal("unadmitted_toolchain", "tool path leaves retained prefix")
        if not resolved.is_file() or not os.access(resolved, os.X_OK):
            raise Refusal("unadmitted_toolchain", "retained tool is unavailable")
        paths[name] = resolved
    target_result = run_child([paths["gcc"], "-dumpmachine"], cwd=ROOT,
                              timeout=CHILD_TIMEOUT, output_limit=256)
    target = target_result.stdout.decode("ascii", "strict").strip()
    if target_result.returncode != 0 or target != "sh-elf":
        raise Refusal("unadmitted_toolchain", "cross compiler target differs")
    return {"root": root.resolve(), "paths": paths, "identity": {name: tools[name] for name in required},
            "target": target}


def preflight_inputs(archive_value, toolchain_value):
    lock, gcc = load_lock()
    archive = archive_path(archive_value, gcc)
    archive_identity = verify_archive(archive, gcc)
    tools = toolchain_admission(toolchain_value)
    tar, member_count, index, expanded = safe_archive_index(archive, gcc["max_expanded_bytes"])
    return {"lock": lock, "gcc": gcc, "archive": archive, "archive_identity": archive_identity,
            "toolchain": tools, "archive_members": member_count, "expanded_bytes": expanded,
            "tar": tar, "source_index": index}


def normalize_archive_path(path):
    stack = []
    for part in PurePosixPath(path).parts:
        if part in ("", "."):
            continue
        if part == "..":
            if not stack:
                raise Refusal("include_escape")
            stack.pop()
        else:
            stack.append(part)
    return "/".join(stack)


def read_member(tar, index, name):
    member = index.get(name)
    if member is None or not member.isfile():
        raise Refusal("missing_source_member", name[-120:])
    if member.size > MAX_SOURCE_BYTES:
        raise Refusal("source_member_bound", name[-120:])
    stream = tar.extractfile(member)
    if stream is None:
        raise Refusal("unreadable_source_member", name[-120:])
    with stream:
        data = stream.read(MAX_SOURCE_BYTES + 1)
    if len(data) != member.size or len(data) > MAX_SOURCE_BYTES:
        raise Refusal("source_member_bound", name[-120:])
    return data


def build_archive_source_cache(archive, index, cache_root):
    source_root = ROOT_NAME + "/" + TESTSUITE_SUFFIX + "/"
    suffixes = {".c", ".h", ".inc", ".def", ".S", ".s"}
    selected = {name: member for name, member in index.items()
                if name.startswith(source_root) and member.isfile()
                and PurePosixPath(name).suffix in suffixes}
    total_bytes = sum(member.size for member in selected.values())
    if len(selected) > MAX_ARCHIVE_SOURCE_CACHE_FILES or total_bytes > MAX_ARCHIVE_SOURCE_CACHE_BYTES:
        raise Refusal("source_cache_bound")
    cache_root.mkdir(mode=0o700)
    metadata = {}
    remaining = set(selected)
    try:
        with tarfile.open(archive, "r|xz") as stream:
            for member in stream:
                expected = selected.get(member.name)
                if expected is None:
                    continue
                if not member.isfile() or member.size != expected.size:
                    raise Refusal("source_cache_changed")
                extractor = stream.extractfile(member)
                if extractor is None:
                    raise Refusal("source_cache_read_failed")
                digest = hashlib.sha256()
                chunks = []
                read = 0
                with extractor:
                    while True:
                        block = extractor.read(64 * 1024)
                        if not block:
                            break
                        read += len(block)
                        if read > member.size:
                            raise Refusal("source_cache_read_failed")
                        digest.update(block)
                        if member.size <= MAX_SOURCE_BYTES:
                            chunks.append(block)
                if read != member.size:
                    raise Refusal("source_cache_read_failed")
                entry = {"bytes": member.size, "sha256": digest.hexdigest(), "cached": member.size <= MAX_SOURCE_BYTES}
                if entry["cached"]:
                    relative = PurePosixPath(member.name).relative_to(ROOT_NAME)
                    destination = cache_root.joinpath(*relative.parts)
                    destination.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
                    destination.write_bytes(b"".join(chunks))
                    destination.chmod(0o600)
                metadata[member.name] = entry
                remaining.remove(member.name)
        if remaining:
            raise Refusal("source_cache_incomplete")
    except (OSError, tarfile.TarError) as error:
        raise Refusal("source_cache_read_failed", type(error).__name__) from error
    return {"root": cache_root, "metadata": metadata,
            "files": len(metadata), "bytes": total_bytes}


INCLUDE = re.compile(rb"^[ \t]*#[ \t]*include[ \t]*(\"([^\"\r\n]+)\"|<([^>\r\n]+)>)", re.MULTILINE)
INCLUDE_LINE = re.compile(rb"^[ \t]*#[ \t]*include\b([^\r\n]*)", re.MULTILINE)
DIRECTIVE_START = re.compile(r"\{[ \t\r\n]*(dg-[A-Za-z0-9_-]+)\b")
PROJECT_INCLUDE_ROOT = ROOT / "tests/fixtures/sh4/torture_include"
SUPPORTED_DIRECTIVES = {
    "dg-options", "dg-additional-options", "dg-add-options", "dg-do",
    "dg-require-alias", "dg-require-effective-target", "dg-require-stack-size",
    "dg-require-weak", "dg-skip-if", "dg-xfail-if", "dg-xfail-run-if",
    "dg-timeout-factor", "dg-prune-output",
}
EFFECTIVE_TARGETS = {
    "int32plus": True, "int32": True, "longlong64": True, "double64plus": True,
    "stdint_types": True, "label_values": True, "indirect_jumps": True,
    "indirect_calls": True, "return_address": True, "aliases": True, "weak": True,
    "stack_size": True, "freestanding": False, "fpic": True,
    "size20plus": True, "newlib_nano_io": False, "vxworks_kernel": False,
    "nvptx_softstack": False, "ia32": False,
    "trampolines": False, "untyped_assembly": False,
    "run_expensive_tests": False, "fileio": False, "c99_runtime": False,
    "unwrapped": False, "int128": False, "mmap": False, "dfp": False,
    "dfprt": False,
}
SAFE_TEST_OPTIONS = {
    "-fpermissive", "-fgnu89-inline", "-fwrapv", "-Wno-psabi", "-fmodulo-sched",
    "-fno-inline", "-fno-common", "-fno-vect-cost-model", "-fno-ira-share-spill-slots",
    "-Wno-shift-overflow", "-fno-builtin-abort", "-fno-tree-coalesce-vars",
    "-fomit-frame-pointer", "-fexpensive-optimizations", "-fno-tree-bit-ccp",
    "-ffast-math", "-fno-dce", "-fno-strict-aliasing", "-fno-tree-ccp",
    "-fno-tree-dominator-opts", "-fno-tree-vrp", "-foptimize-strlen",
    "-fno-trapping-math", "-fno-early-inlining", "-fno-ipa-cp",
    "-Wformat-overflow=2", "-Wno-pointer-to-int-cast", "-Wno-old-style-definition",
    "-finstrument-functions", "-finput-charset=utf-8", "-mcheck-zero-division",
}
SAFE_STANDARDS = {"-std=gnu89", "-std=gnu90", "-std=gnu99", "-std=gnu11", "-std=gnu17",
                  "-std=c89", "-std=c90", "-std=c99", "-std=c11", "-std=c17"}
SAFE_BASE_FLAGS = ["-std=gnu89", "-m4-nofpu", "-ml", "-ffreestanding", "-fno-builtin", "-fno-common",
                   "-fno-stack-protector", "-fno-pic", "-fno-pie", "-fno-unwind-tables",
                   "-fno-asynchronous-unwind-tables", "-fno-tree-loop-distribute-patterns"]
_ARCHIVE_READ_LOCK = threading.Lock()


def _tcl_word(value, start):
    if start >= len(value):
        raise ValueError("missing Tcl word")
    opener = value[start]
    if opener == "{":
        depth = 1
        result = []
        index = start + 1
        while index < len(value):
            char = value[index]
            if char == "\\" and index + 1 < len(value):
                following = value[index + 1]
                if following in "\r\n":
                    index += 1
                    if value[index] == "\r" and index + 1 < len(value) and value[index + 1] == "\n":
                        index += 1
                    index += 1
                    result.append(" ")
                    continue
                result.extend((char, following))
                index += 2
                continue
            if char == "{":
                depth += 1
                result.append(char)
            elif char == "}":
                depth -= 1
                if depth == 0:
                    return "".join(result), index + 1
                result.append(char)
            else:
                result.append(char)
            index += 1
        raise ValueError("unclosed Tcl brace")
    if opener == '"':
        result = []
        index = start + 1
        while index < len(value):
            char = value[index]
            if char == "\\" and index + 1 < len(value):
                following = value[index + 1]
                if following == "\n":
                    result.append(" ")
                elif following == "\r" and index + 2 < len(value) and value[index + 2] == "\n":
                    result.append(" ")
                    index += 1
                else:
                    result.append(following)
                index += 2
                continue
            if char == '"':
                return "".join(result), index + 1
            result.append(char)
            index += 1
        raise ValueError("unclosed Tcl quote")
    if opener == "\\":
        raise ValueError("escaped Tcl word is unsupported")
    index = start
    result = []
    while index < len(value) and not value[index].isspace():
        if value[index] in "{}\"":
            raise ValueError("Tcl word concatenation is unsupported")
        if value[index] == "\\":
            if index + 1 >= len(value):
                raise ValueError("trailing Tcl escape")
            result.append(value[index + 1])
            index += 2
        else:
            result.append(value[index])
            index += 1
    return "".join(result), index


def parse_tcl_words(value):
    words = []
    index = 0
    while index < len(value):
        while index < len(value) and value[index].isspace():
            index += 1
        if index == len(value):
            break
        word, index = _tcl_word(value, index)
        words.append(word)
        if index < len(value) and not value[index].isspace():
            raise ValueError("Tcl words must be separated")
    return words


def parse_directives(data):
    text = data.decode("utf-8", "replace")
    found = []
    comments = []
    index = 0
    while index < len(text):
        if text.startswith("//", index):
            end = text.find("\n", index + 2)
            if end < 0:
                end = len(text)
            comments.append(text[index + 2:end])
            index = end
        elif text.startswith("/*", index):
            end = text.find("*/", index + 2)
            if end < 0:
                return [("dg-unknown", [], "malformed")]
            comments.append(text[index + 2:end])
            index = end + 2
        elif text[index] in "\"'":
            quote = text[index]
            index += 1
            while index < len(text):
                if text[index] == "\\":
                    index += 2
                elif text[index] == quote:
                    index += 1
                    break
                else:
                    index += 1
        else:
            index += 1
    for comment in comments:
        cursor = 0
        while True:
            match = DIRECTIVE_START.search(comment, cursor)
            if match is None:
                break
            name = match.group(1)
            try:
                command, end = _tcl_word(comment, match.start())
                words = parse_tcl_words(command)
                if not words or words[0] != name:
                    raise ValueError("directive command shape differs")
                found.append((name, words[1:], None))
                cursor = end
            except ValueError:
                found.append((name, [], "malformed"))
                cursor = match.end()
    return found


def _selector_tokens(value):
    tokens = parse_tcl_words(value)
    flattened = []
    for token in tokens:
        if any(char.isspace() for char in token):
            try:
                nested = _selector_tokens(token)
            except ValueError:
                return None
            flattened.extend(nested)
        else:
            flattened.append(token)
    return flattened


def _selector_atom(token, target):
    if token in EFFECTIVE_TARGETS:
        return EFFECTIVE_TARGETS[token]
    if token in {"true", "yes"}:
        return True
    if token in {"false", "no"}:
        return False
    if any(char in token for char in "*?["):
        return fnmatch.fnmatchcase(target, token)
    if token == target:
        return True
    return None


def evaluate_selector(value, target):
    try:
        tokens = _selector_tokens(value)
    except ValueError:
        return None
    if tokens is None or not tokens:
        return None
    if tokens[0] == "target":
        tokens = tokens[1:]
    if not tokens:
        return None

    def evaluate(parts):
        if not parts:
            return None
        if parts[0] in ("!", "not"):
            child = evaluate(parts[1:])
            return None if child is None else not child
        for operators, combine in (({"||", "|", "or"}, any), ({"&&", "&", "and"}, all)):
            if any(item in operators for item in parts):
                groups = []
                start = 0
                for index, item in enumerate(parts):
                    if item in operators:
                        groups.append(parts[start:index])
                        start = index + 1
                groups.append(parts[start:])
                values = [evaluate(group) for group in groups]
                if combine is any:
                    if any(item is True for item in values):
                        return True
                    return None if any(item is None for item in values) else False
                if any(item is False for item in values):
                    return False
                return None if any(item is None for item in values) else True
        if len(parts) > 1:
            values = [_selector_atom(item, target) for item in parts]
            if any(item is None for item in values):
                return None
            return any(values)
        return _selector_atom(parts[0], target)

    return evaluate(tokens)


def _safe_integer_expression(value):
    try:
        root = ast.parse(value.strip(), mode="eval").body
    except SyntaxError:
        return None

    def visit(node):
        if isinstance(node, ast.Constant) and type(node.value) is int:
            result = node.value
        elif isinstance(node, ast.BinOp) and type(node.op) in (ast.Add, ast.Sub, ast.Mult):
            left, right = visit(node.left), visit(node.right)
            if left is None or right is None:
                return None
            if isinstance(node.op, ast.Add):
                result = left + right
            elif isinstance(node.op, ast.Sub):
                result = left - right
            else:
                result = left * right
        else:
            return None
        return result if 0 <= result <= 1_000_000 else None

    return visit(root)


def _option_words(value):
    try:
        words = parse_tcl_words(value)
    except ValueError:
        return None
    if len(words) == 1 and any(char.isspace() for char in words[0]):
        try:
            words = parse_tcl_words(words[0])
        except ValueError:
            return None
    return words


def _filter_matches(value, options, *, include):
    words = _option_words(value)
    if words is None:
        return None
    patterns = [word for word in words if word]
    if not patterns:
        return include
    matches = [any(fnmatch.fnmatchcase(option, pattern) for option in options) for pattern in patterns]
    return all(matches) if include else any(matches)


def directive_policy(data, level, target):
    flags = []
    factor = 1
    skip = None
    expected_failure = False
    for name, args, malformed in parse_directives(data):
        if malformed:
            skip = skip or "unhandled_directive:malformed"
            continue
        if name not in SUPPORTED_DIRECTIVES:
            skip = skip or "unhandled_directive:" + name
            continue
        if name in ("dg-options", "dg-additional-options"):
            if not args:
                skip = skip or "unhandled_directive:" + name
                continue
            if len(args) > 1:
                selector = evaluate_selector(args[1], target)
                if selector is None:
                    skip = skip or "unhandled_directive:selector"
                    continue
                if not selector:
                    continue
            words = _option_words(args[0])
            if words is None:
                skip = skip or "directive:invalid_option_list"
                continue
            for word in words:
                if word.startswith("-O"):
                    selected = "-Os" if level == "os" else "-O0"
                    if word != selected:
                        skip = skip or "directive:conflicting_optimization"
                    continue
                if word in ("-fpic", "-fPIC", "-fpie", "-fPIE", "-fno-pic", "-fno-pie"):
                    if word not in ("-fno-pic", "-fno-pie"):
                        skip = skip or "directive:conflicting_codegen_mode"
                    continue
                if (word in SAFE_TEST_OPTIONS or word in SAFE_STANDARDS or word == "-mieee"
                        or word == "-mcheck-zero-division" or word == "-DSIGNAL_SUPPRESS"):
                    flags.append(word)
                else:
                    skip = skip or "directive:option_outside_closed_set"
            continue
        if name == "dg-add-options":
            if len(args) != 1:
                skip = skip or "unhandled_directive:" + name
            elif args[0] == "ieee":
                flags.append("-mieee")
            elif args[0] == "stack_size":
                flags.append("-DSTACK_SIZE=" + str(STACK_BYTES))
            else:
                skip = skip or "unhandled_directive:add_options"
            continue
        if name == "dg-do":
            if not args:
                skip = skip or "unhandled_directive:" + name
            elif args[0] != "run":
                skip = skip or "directive:do_" + re.sub(r"[^a-z0-9_-]", "_", args[0])[:40]
            elif len(args) > 1:
                selector = evaluate_selector(args[1], target)
                if selector is None:
                    skip = skip or "unhandled_directive:selector"
                elif not selector:
                    skip = skip or "directive:target_mismatch"
            continue
        if name == "dg-require-effective-target":
            if not args:
                skip = skip or "unhandled_directive:" + name
                continue
            for feature in args:
                result = EFFECTIVE_TARGETS.get(feature)
                if result is None:
                    skip = skip or "unhandled_directive:effective_target"
                elif not result:
                    skip = skip or "directive:requires_" + re.sub(r"[^a-z0-9_-]", "_", feature)[:40]
            continue
        if name in ("dg-require-alias", "dg-require-weak"):
            if args not in ([], [""]):
                skip = skip or "unhandled_directive:" + name
            continue
        if name == "dg-require-stack-size":
            requested = _safe_integer_expression(args[0]) if len(args) == 1 else None
            if requested is None:
                skip = skip or "unhandled_directive:stack_size"
            elif requested > STACK_BYTES:
                skip = skip or "directive:requires_stack_size"
            continue
        if name == "dg-skip-if":
            if len(args) < 2 or len(args) > 4:
                skip = skip or "unhandled_directive:" + name
                continue
            selector = evaluate_selector(args[1], target)
            if selector is None:
                skip = skip or "unhandled_directive:selector"
                continue
            effective_flags = [optimization_for(level), *flags]
            include_match = _filter_matches(args[2], effective_flags, include=True) if len(args) > 2 else True
            exclude_match = _filter_matches(args[3], effective_flags, include=False) if len(args) > 3 else False
            if include_match is None or exclude_match is None:
                skip = skip or "unhandled_directive:skip_flags"
            elif selector and include_match and not exclude_match:
                skip = skip or "directive:skip_if"
            continue
        if name in ("dg-xfail-if", "dg-xfail-run-if"):
            if len(args) < 2 or len(args) > 4:
                skip = skip or "unhandled_directive:" + name
                continue
            selector = evaluate_selector(args[1], target)
            if selector is None:
                skip = skip or "unhandled_directive:selector"
            elif selector:
                include_match = _filter_matches(args[2], [optimization_for(level), *flags], include=True) if len(args) > 2 else True
                exclude_match = _filter_matches(args[3], [optimization_for(level), *flags], include=False) if len(args) > 3 else False
                if include_match is None or exclude_match is None:
                    skip = skip or "unhandled_directive:xfail_flags"
                elif include_match and not exclude_match:
                    expected_failure = True
            continue
        if name == "dg-timeout-factor":
            if len(args) != 1 or not re.fullmatch(r"[0-9]+", args[0]):
                skip = skip or "unhandled_directive:timeout_factor"
                continue
            value = int(args[0])
            if not 1 <= value <= MAX_TIMEOUT_FACTOR:
                skip = skip or "directive:timeout_factor_outside_bound"
            else:
                factor = max(factor, value)
            continue
        if name == "dg-prune-output":
            if len(args) != 1 or len(args[0]) > 256 or any(ord(char) < 0x20 for char in args[0]):
                skip = skip or "unhandled_directive:prune_output"
            continue
    return {"flags": flags, "factor": factor, "skip": skip,
            "expected_failure": expected_failure}


def _archive_include_candidates(source_name, relative):
    testsuite = ROOT_NAME + "/" + TESTSUITE_SUFFIX
    execute = ROOT_NAME + "/" + EXECUTE_SUFFIX
    candidates = [str(PurePosixPath(source_name).parent / relative), testsuite + "/" + relative,
                  execute + "/" + relative]
    normalized = []
    for candidate in candidates:
        item = normalize_archive_path(candidate)
        if item.startswith(testsuite + "/") and item not in normalized:
            normalized.append(item)
    return normalized


def source_closure(tar, index, testcase, source_cache=None):
    normalized = normalize_archive_path(testcase)
    allowed_root = ROOT_NAME + "/" + TESTSUITE_SUFFIX
    if not normalized.startswith(allowed_root + "/") or not normalized.endswith(".c"):
        raise Refusal("unexpected_source_layout")
    archive_sources = {}
    archive_metadata = {}
    project_headers = {}
    missing = set()
    too_large = []
    pending = [("archive", normalized)]
    total_bytes = 0
    while pending:
        kind, name = pending.pop()
        target = archive_sources if kind == "archive" else project_headers
        if name in target:
            continue
        if kind == "archive":
            if source_cache is None:
                data = read_member(tar, index, name)
                archive_metadata[name] = {"bytes": len(data), "sha256": sha256(data)}
            else:
                entry = source_cache["metadata"].get(name)
                if entry is None:
                    if name == normalized:
                        raise Refusal("missing_source_member", name[-120:])
                    missing.add("include_unindexed/" + name[len(allowed_root) + 1:])
                    continue
                archive_metadata[name] = {"bytes": entry["bytes"], "sha256": entry["sha256"]}
                if not entry["cached"]:
                    if name == normalized:
                        too_large.append(name)
                    else:
                        missing.add("include_too_large/" + name[len(allowed_root) + 1:])
                    continue
                relative = PurePosixPath(name).relative_to(ROOT_NAME)
                cached_path = source_cache["root"].joinpath(*relative.parts)
                data = bounded_read(cached_path, MAX_SOURCE_BYTES, "cached_source")
                if len(data) != entry["bytes"] or sha256(data) != entry["sha256"]:
                    raise Refusal("source_cache_changed")
            display = name[len(ROOT_NAME) + 1:]
        else:
            path = PROJECT_INCLUDE_ROOT / name
            try:
                data = bounded_read(path, MAX_SOURCE_BYTES, "project_header")
            except Refusal as error:
                if error.reason.startswith("missing_"):
                    missing.add("project/" + name)
                    continue
                raise
            display = "project/" + name
        total_bytes += len(data)
        if len(archive_sources) + len(project_headers) >= MAX_INCLUDE_COUNT or total_bytes > MAX_SOURCE_SET_BYTES:
            raise Refusal("source_closure_bound")
        target[name] = data
        parent = (PurePosixPath(name).parent if kind == "archive" else PurePosixPath(name).parent)
        for include_line in INCLUDE_LINE.finditer(data):
            remainder = include_line.group(1).lstrip()
            if not (remainder.startswith(b'"') or remainder.startswith(b"<")):
                missing.add("include/dynamic")
        for _whole, quoted, angled in INCLUDE.findall(data):
            raw = (quoted or angled).decode("utf-8", "strict")
            if "\\" in raw or raw.startswith("/") or "\x00" in raw:
                raise Refusal("include_escape")
            is_project = bool(angled) and "/" not in raw and (PROJECT_INCLUDE_ROOT / raw).is_file()
            if kind == "project":
                project_candidate = normalize_archive_path(str(parent / raw))
                if is_project:
                    pending.append(("project", raw))
                elif (PROJECT_INCLUDE_ROOT / project_candidate).is_file():
                    pending.append(("project", project_candidate))
                else:
                    missing.add("project/" + raw)
                continue
            if is_project:
                pending.append(("project", raw))
                continue
            candidates = _archive_include_candidates(name, raw)
            child = next((candidate for candidate in candidates if candidate in index and index[candidate].isfile()), None)
            if child is not None:
                pending.append(("archive", child))
            elif angled:
                missing.add("header/" + raw)
            else:
                missing.add("include/" + raw)
    return {"archive": archive_sources, "archive_metadata": archive_metadata,
            "project": project_headers, "missing": sorted(missing), "too_large": sorted(too_large)}


def write_private_sources(work, closure):
    source_root = work / "source"
    source_root.mkdir(mode=0o700)
    written = {}
    for name, data in closure["archive"].items():
        relative = PurePosixPath(name).relative_to(ROOT_NAME)
        target = source_root.joinpath(*relative.parts)
        target.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
        target.write_bytes(data)
        target.chmod(0o600)
        written[name] = target
    return written


def run_child(argv, cwd, timeout=CHILD_TIMEOUT, output_limit=MAX_OUTPUT_BYTES):
    process = None
    try:
        process = subprocess.Popen([str(item) for item in argv], cwd=cwd, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, start_new_session=True)
    except OSError as error:
        raise Refusal("harness_refusal", "child could not start") from error
    streams = {process.stdout: bytearray(), process.stderr: bytearray()}
    selector = selectors.DefaultSelector()
    for pipe in streams:
        os.set_blocking(pipe.fileno(), False)
        selector.register(pipe, selectors.EVENT_READ)
    deadline = time.monotonic() + timeout
    total = 0
    try:
        while selector.get_map():
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise Refusal("harness_timeout")
            for key, _ in selector.select(min(remaining, 0.05)):
                try:
                    block = os.read(key.fileobj.fileno(), 8192)
                except BlockingIOError:
                    continue
                if not block:
                    selector.unregister(key.fileobj)
                    continue
                total += len(block)
                if total > output_limit:
                    raise Refusal("harness_output_bound")
                streams[key.fileobj].extend(block)
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise Refusal("harness_timeout")
        process.wait(timeout=remaining)
    except Refusal:
        _terminate_group(process)
        raise
    except (OSError, subprocess.TimeoutExpired) as error:
        _terminate_group(process)
        raise Refusal("harness_timeout" if isinstance(error, subprocess.TimeoutExpired) else "harness_refusal") from error
    finally:
        selector.close()
        for pipe in streams:
            pipe.close()
    return subprocess.CompletedProcess([str(item) for item in argv], process.returncode,
                                       bytes(streams[process.stdout]), bytes(streams[process.stderr]))


def _kill_group(process, timeout=2.0):
    """SIGKILL the group this child leads.

    Darwin answers EPERM, not ESRCH, while the group holds only exited, unreaped
    processes: reap ours and ask again. EPERM that outlasts the bound is raised,
    so a live process that cannot be signalled is never reported as killed."""
    deadline = time.monotonic() + timeout
    while True:
        try:
            os.killpg(process.pid, signal.SIGKILL)
            return
        except ProcessLookupError:
            return
        except PermissionError:
            process.poll()
            if time.monotonic() >= deadline:
                raise
            time.sleep(0.01)


def _terminate_group(process):
    try:
        os.killpg(process.pid, signal.SIGTERM)
    except ProcessLookupError:
        return
    except PermissionError:
        pass  # Perhaps only unreaped members; reap below and let SIGKILL decide.
    try:
        process.wait(timeout=1)
    except subprocess.TimeoutExpired:
        pass
    # Reap descendants which ignore TERM even if the group leader already exited.
    _kill_group(process)
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        pass


def decode_protocol(result, expected):
    if not isinstance(result.stdout, (bytes, bytearray)):
        stdout = str(result.stdout).encode("utf-8", "replace")
    else:
        stdout = bytes(result.stdout)
    stderr = result.stderr if isinstance(result.stderr, (bytes, bytearray)) else str(result.stderr).encode()
    if len(stdout) > RUNNER_OUTPUT_BYTES or len(stderr) > RUNNER_OUTPUT_BYTES:
        raise Refusal("harness_output_bound")
    if stdout.count(b"\n") != 1 or b"\r" in stdout or not stdout.endswith(b"\n") or stderr:
        raise Refusal("bad_protocol")
    value = strict_json_bytes(stdout[:-1], "protocol")
    if result.returncode != 0:
        if isinstance(value, dict) and value.get("status") == "refused" and value.get("schema") == 1:
            raise Refusal("harness_refusal", str(value.get("reason", "runner refused")))
        raise Refusal("harness_refusal", "runner exited unsuccessfully")
    fields = {"schema", "status", "profile", "identity", "image_bytes", "load", "entry", "budget",
              "chunk", "run_calls", "retired", "stop", "pc", "fault_address", "fault_opcode_address",
              "fault_opcode",
              "gpr", "t", "pending_branch", "branch_target"}
    if not isinstance(value, dict) or set(value) != fields:
        raise Refusal("bad_protocol", "field inventory")
    if type(value["schema"]) is not int or value["schema"] != 1 or value["status"] != "observed":
        raise Refusal("bad_protocol", "schema or status")
    if value["profile"] != PROGRAM_PROFILE or not isinstance(value["identity"], str) or not value["identity"]:
        raise Refusal("bad_protocol", "profile or build identity")
    for name in ("image_bytes", "load", "entry", "budget", "chunk", "run_calls", "retired", "pc",
                 "fault_address", "t", "pending_branch", "branch_target"):
        if type(value[name]) is not int or value[name] < 0 or value[name] > 0xFFFFFFFFFFFFFFFF:
            raise Refusal("bad_protocol", name)
    if (value["image_bytes"] != expected["image_bytes"] or value["budget"] != expected["budget"]
            or value["chunk"] != expected["chunk"] or value["load"] != LOAD_ADDRESS
            or value["entry"] != LOAD_ADDRESS or value["retired"] > value["budget"]
            or value["run_calls"] < 1 or value["t"] not in (0, 1)
            or value["pending_branch"] not in (0, 1)):
        raise Refusal("bad_protocol", "requested work or bounds disagree")
    if not isinstance(value["gpr"], list) or len(value["gpr"]) != 16 or any(
            type(item) is not int or not 0 <= item <= 0xFFFFFFFF for item in value["gpr"]):
        raise Refusal("bad_protocol", "register snapshot")
    if value["stop"] not in STOP_NAMES.values():
        raise Refusal("bad_protocol", "unknown stop")
    if value["fault_opcode"] is not None and (
            type(value["fault_opcode"]) is not int or not 0 <= value["fault_opcode"] <= 0xFFFF):
        raise Refusal("bad_protocol", "fault opcode")
    if value["fault_opcode_address"] is not None and (
            type(value["fault_opcode_address"]) is not int
            or not LOAD_ADDRESS <= value["fault_opcode_address"] <= LOAD_ADDRESS + value["image_bytes"] - 2
            or (value["fault_opcode_address"] & 1) != 0):
        raise Refusal("bad_protocol", "fault opcode address")
    if (value["fault_opcode"] is None) != (value["fault_opcode_address"] is None):
        raise Refusal("bad_protocol", "fault opcode address/value pairing")
    if value["fault_opcode"] is not None and value["fault_opcode_address"] != value["pc"]:
        raise Refusal("bad_protocol", "opcode was not read at the reported guest PC")
    if value["stop"] == "unsupported_opcode" and value["fault_opcode"] is None:
        raise Refusal("bad_protocol", "unsupported stop lacks a public opcode read")
    if value["stop"] == "budget" and value["retired"] != value["budget"]:
        raise Refusal("bad_protocol", "budget stop did not consume requested work")
    value["r0"] = value["gpr"][0]
    value["r1"] = value["gpr"][1]
    value["outcome"] = classify(value)
    return value


def classify(value):
    stop = value["stop"]
    if stop == "program_return":
        if value["pc"] != PROGRAM_EXIT:
            return "stray_return"
        if value["r1"] == ABORT_TAG:
            return "abort"
        if value["r1"] == 0:
            return "stray_return"
        if value["r1"] != EXIT_TAG:
            return "wrong_tag"
        return "pass" if value["r0"] == 0 else "exit_nonzero"
    if stop == "unsupported_opcode":
        if value["fault_opcode_address"] == value["pc"] and value["fault_opcode"] == 0xC300:
            return "trap"
        opcode = value["fault_opcode"]
        return "unsupported:unknown" if opcode is None else "unsupported:0x%04x" % opcode
    if stop == "budget":
        return "budget"
    if stop.endswith("_fault") or stop == "illegal_slot":
        return "guest_fault:" + stop.removesuffix("_fault")
    if stop == "serial_full":
        return "guest_fault:serial_full"
    return "guest_fault:" + stop


def execute_image(runner, image, budget=MAX_GUEST_BUDGET, chunk=65536, timeout=CHILD_TIMEOUT):
    if not isinstance(image, bytes) or not 0 < len(image) <= 65536:
        raise Refusal("image_bounds")
    if type(budget) is not int or not 0 < budget <= MAX_GUEST_BUDGET:
        raise Refusal("budget_bounds")
    if type(chunk) is not int or not 0 < chunk <= MAX_CHUNK:
        raise Refusal("chunk_bounds")
    runner_path = Path(runner)
    if not runner_path.is_absolute():
        runner_path = absolute(runner_path)
    if runner_path.is_symlink() or not runner_path.is_file() or not os.access(runner_path, os.X_OK):
        raise Refusal("harness_refusal", "runner executable is unavailable")
    with tempfile.TemporaryDirectory(prefix=".gcc-image-") as temp_name:
        image_path = Path(temp_name) / "guest.bin"
        image_path.write_bytes(image)
        image_path.chmod(0o600)
        args = [runner_path, "--image", image_path, "--size", str(len(image)), "--budget", str(budget),
                "--chunk", str(chunk)]
        result = run_child(args, cwd=ROOT, timeout=timeout, output_limit=RUNNER_OUTPUT_BYTES * 2)
    return decode_protocol(result, {"image_bytes": len(image), "budget": budget, "chunk": chunk})


def gcc_paths(admission):
    paths = admission["paths"]
    return {name: paths[name] for name in ("gcc", "as", "ld", "objcopy", "nm")}


def optimization_for(level):
    if level not in ("os", "o0"):
        raise Refusal("invalid_level")
    return "-Os" if level == "os" else "-O0"


def _base_compile_flags(work, level):
    return ["-g0", "-fno-ident", "-ffile-prefix-map=" + str(work) + "=/gcc-torture",
            *SAFE_BASE_FLAGS, optimization_for(level)]


def prepare_lane_support(root, tools, level):
    support = root / ("support-" + level)
    support.mkdir(mode=0o700)
    flags = _base_compile_flags(support, level)
    include = str(PROJECT_INCLUDE_ROOT)
    start = ROOT / "tests/fixtures/sh4/torture_start.S"
    stubs = ROOT / "tests/fixtures/sh4/torture_stubs.c"
    start_obj = support / "start.o"
    stubs_obj = support / "stubs.o"
    for source, output, extra in (
            (start, start_obj, []),
            (stubs, stubs_obj, ["-nostdinc", "-I", include])):
        result = run_child([tools["gcc"], *flags, *extra, "-c", source, "-o", output],
                           cwd=support, timeout=CHILD_TIMEOUT, output_limit=MAX_OUTPUT_BYTES)
        if result.returncode != 0:
            raise Refusal("support_compile_failed")
    return {"root": support, "start": start_obj, "stubs": stubs_obj, "level": level}


def _link_failure_reason(tools, work, objects):
    undefined = set()
    for obj in objects:
        result = run_child([tools["nm"], "-u", obj], cwd=work, timeout=CHILD_TIMEOUT,
                           output_limit=RUNNER_OUTPUT_BYTES)
        if result.returncode != 0:
            raise Refusal("harness_refusal", "cross-nm could not inspect a failed link")
        for line in result.stdout.decode("utf-8", "replace").splitlines():
            fields = line.split()
            if fields:
                undefined.add(fields[-1])
    provided = {"_main", "_exit", "_abort", "_memcpy", "_memmove", "_memset", "_memcmp",
                "_strlen", "_strcmp", "_strncmp", "_strcpy", "_strncpy", "_strcat", "_strncat",
                "_strchr", "_strrchr", "_strstr"}
    unresolved = sorted(undefined - provided)
    if unresolved and any(re.fullmatch(r"_+(?:__[A-Za-z0-9]+|(?:mul|div|mod|ashl|ashr|lshr|cmp|fix|float)[A-Za-z0-9_]+)", name)
                          for name in unresolved):
        return "needs_libgcc"
    if unresolved and all(name.startswith("_") for name in unresolved):
        return "needs_libc"
    return "compile_error"


def compile_guest(work, source_path, tools, support, directive_flags=()):
    level = support["level"]
    build = work / "build"
    build.mkdir(mode=0o700)
    linker = ROOT / "tests/fixtures/sh4/torture.ld"
    common = _base_compile_flags(work, level)
    compile_flags = [*common, *directive_flags, "-nostdinc", "-I", str(PROJECT_INCLUDE_ROOT)]
    source_root = work / "source" / ROOT_NAME / TESTSUITE_SUFFIX
    if source_root.exists():
        compile_flags.extend(("-I", str(source_root), "-I", str(source_root / "gcc.c-torture/execute")))
    source_obj = build / "case.o"
    stubs_obj = support["stubs"]
    elf = build / "guest.elf"
    binary = build / "guest.bin"
    commands = [
        [tools["gcc"], *compile_flags, "-c", source_path, "-o", source_obj],
        [tools["gcc"], "-nostdlib", "-nostartfiles", "-nodefaultlibs", "-Wl,--no-undefined",
         "-Wl,-T," + str(linker), "-Wl,-Map," + str(build / "guest.map"), support["start"],
         stubs_obj, source_obj, "-o", elf],
        [tools["objcopy"], "-O", "binary", "-j", ".text", "-j", ".rodata", "-j", ".data",
         "-j", ".image_pad", elf, binary],
    ]
    for index, argv in enumerate(commands):
        result = run_child(argv, cwd=work, timeout=CHILD_TIMEOUT, output_limit=MAX_OUTPUT_BYTES)
        if result.returncode != 0:
            if index == 0:
                raise Refusal("compile_error")
            if index == 1:
                raise Refusal(_link_failure_reason(tools, work,
                                                   (support["start"], stubs_obj, source_obj)))
            raise Refusal("harness_refusal", "objcopy step failed")
        if index == 1:
            image_map = bounded_read(build / "guest.map", MAX_OUTPUT_BYTES, "link_map")
            if re.search(rb"(?m)^\s*\.(?:init_array|ctors)(?:\s|$)", image_map):
                raise Refusal("needs_constructors")
    try:
        image = bounded_read(binary, 65536, "image")
    except Refusal as error:
        if error.reason == "oversize_image":
            raise Refusal("image_too_large") from error
        raise
    if not image:
        raise Refusal("harness_refusal", "linked image is empty")
    return {"image": image, "elf": elf, "binary": binary,
            "flags": [*SAFE_BASE_FLAGS, optimization_for(level), *directive_flags, "-nostdinc",
                      "-I", "<project-torture-headers>", "-ffile-prefix-map=<task-scratch>=/gcc-torture"],
            "link_flags": ["-nostdlib", "-nostartfiles", "-nodefaultlibs", "-Wl,--no-undefined"],
            "image_sha256": sha256(image)}


def safe_record_path(value, scratch):
    path = absolute(value)
    if path.is_symlink() or path.resolve().parent != scratch.resolve():
        raise Refusal("unsafe_record_path", "record must be a new file directly under scratch")
    if path.exists():
        raise Refusal("record_exists", "evidence is preserved; choose a new destination")
    return path


def write_record(path, value):
    payload = (json.dumps(value, indent=2, sort_keys=True) + "\n").encode("utf-8")
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(path, flags, 0o600)
    with os.fdopen(fd, "wb") as stream:
        stream.write(payload)


def load_json_file(path, label):
    return strict_json_bytes(bounded_read(path, 128 * 1024 * 1024, label), label)


def _execution_snapshot(value):
    state_fields = ("stop", "pc", "fault_address", "fault_opcode_address", "fault_opcode", "gpr",
                    "t", "pending_branch", "branch_target")
    return {"chunk": value["chunk"], "budget": value["budget"], "run_calls": value["run_calls"],
            "retired": value["retired"], "outcome": value["outcome"],
            "core_identity": value["identity"],
            "state": {name: value[name] for name in state_fields}}


def _source_input_metadata(closure):
    result = {}
    for name, metadata in closure["archive_metadata"].items():
        relative = name[len(ROOT_NAME) + 1:]
        result[relative] = metadata
    for name, data in closure["project"].items():
        relative = (Path("tests/fixtures/sh4/torture_include") / name).as_posix()
        result[relative] = {"bytes": len(data), "sha256": sha256(data)}
    return dict(sorted(result.items()))


def _case_record(name, level, closure, policy, status, outcome, **extra):
    return {"name": name, "level": level, "source_inputs": _source_input_metadata(closure),
            "missing_includes": closure["missing"],
            "policy": {"flags": policy["flags"], "timeout_factor": policy["factor"],
                       "expected_failure": policy["expected_failure"]},
            "status": status, "outcome": outcome, **extra}


def _classify_refusal(error):
    skipped = {"needs_header", "compile_error", "needs_libgcc", "needs_libc", "image_too_large",
               "needs_constructors"}
    failed = {"harness_timeout", "harness_output_bound", "bad_protocol"}
    if error.reason in skipped:
        return "skipped", error.reason
    if error.reason in failed:
        return "failed", error.reason
    raise error


def _run_stub_guest_controls(root, tools, supports, runner):
    source = ROOT / "tests/fixtures/sh4/torture_stubs_selfcheck.c"
    source_bytes = bounded_read(source, MAX_SOURCE_BYTES, "stub_control_source")
    expectations = (("returns_zero", (), "pass"),
                    ("calls_exit", ("-DDB_TORTURE_SELF_EXIT",), "exit_nonzero"),
                    ("calls_abort", ("-DDB_TORTURE_SELF_ABORT",), "abort"))
    controls = []
    for level, support in supports.items():
        for name, flags, expected in expectations:
            with tempfile.TemporaryDirectory(prefix=".stub-control-", dir=root) as temp_name:
                work = Path(temp_name)
                compiled = compile_guest(work, source, tools, support, flags)
                observed = execute_image(runner, compiled["image"], budget=BASE_GUEST_BUDGET,
                                         chunk=FIRST_CHUNK, timeout=CHILD_TIMEOUT)
            if observed["outcome"] != expected:
                raise Refusal("stub_guest_control_failed", name)
            controls.append({"name": name, "level": level, "expected": expected,
                             "outcome": observed["outcome"],
                             "source_sha256": sha256(source_bytes),
                             "image": {"bytes": len(compiled["image"]),
                                       "sha256": compiled["image_sha256"]},
                             "execution": _execution_snapshot(observed)})
    return controls


def _case_input_outcome(item):
    return {key: item[key] for key in ("name", "level", "source_inputs", "missing_includes", "policy",
                                       "status", "outcome")}


def _summary_for(cases):
    counts = {"passed": 0, "skipped": 0, "failed": 0}
    reasons = {}
    for item in cases:
        counts[item["status"]] += 1
        reasons[item["outcome"]] = reasons.get(item["outcome"], 0) + 1
    return {"attempted": len(cases), **counts, "by_outcome": dict(sorted(reasons.items()))}


def _manifest_from_record(record):
    if not isinstance(record, dict) or record.get("schema") != 1 or record.get("status") != "observed_complete":
        raise Refusal("incomplete_observation")
    if record.get("repeat_validation") not in ("passed", "passed_with_budget_conflicts"):
        raise Refusal("repeat_validation_failed")
    levels = record.get("levels")
    if not isinstance(levels, dict) or set(levels) != {"os", "o0"}:
        raise Refusal("incomplete_observation", "both optimization levels are required")
    manifest_levels = {}
    for level in ("os", "o0"):
        observed = levels[level]
        cases = observed.get("cases") if isinstance(observed, dict) else None
        if not isinstance(cases, list) or not cases:
            raise Refusal("incomplete_observation", "empty level")
        summary = _summary_for(cases)
        if summary != observed.get("summary") or summary["passed"] < 1:
            raise Refusal("invalid_pass_floor", level)
        if any(item["status"] == "failed" and item["outcome"] == "repeat_disagreement" for item in cases):
            raise Refusal("repeat_disagreement", level)
        for item in cases:
            if item["status"] == "passed":
                repeat = item.get("repeat")
                first = item.get("execution")
                if (not isinstance(repeat, dict) or not isinstance(first, dict)
                        or repeat.get("chunk") == first.get("chunk") or repeat.get("outcome") != "pass"
                        or repeat.get("retired") != first.get("retired")
                        or repeat.get("state") != first.get("state")
                        or first.get("budget", 0) < 4 * first.get("retired", 0)):
                    raise Refusal("repeat_disagreement", level)
        manifest_levels[level] = {"first_run_summary": summary, "pass_floor": summary["passed"],
                                  "cases": [_case_input_outcome(item) for item in cases]}
    if not record.get("controls") or any(control.get("outcome") != control.get("expected")
                                           for control in record["controls"]):
        raise Refusal("stub_guest_control_failed")
    return {"schema": 1, "status": "pinned", "archive": record["archive"],
            "toolchain": record["toolchain"], "target": record["target"],
            "profile": record["profile"], "lane": record["lane"],
            "project_inputs": record["project_inputs"], "host_runner": record["host_runner"],
            "core_identity": record["core_identity"], "controls": record["controls"],
            "repeat_validation": record["repeat_validation"],
            "levels": manifest_levels}


def check_record_data(record, manifest):
    if not isinstance(record, dict) or record.get("schema") != 1 or record.get("status") != "observed_complete":
        raise Refusal("incomplete_record")
    if not isinstance(manifest, dict) or manifest.get("schema") != 1 or manifest.get("status") != "pinned":
        raise Refusal("invalid_manifest")
    identity_fields = ("archive", "toolchain", "target", "profile", "lane", "project_inputs",
                       "host_runner", "core_identity", "controls", "repeat_validation")
    for field in identity_fields:
        if record.get(field) != manifest.get(field):
            raise Refusal("manifest_drift", field)
    record_levels = record.get("levels")
    manifest_levels = manifest.get("levels")
    if not isinstance(record_levels, dict) or not isinstance(manifest_levels, dict) or set(record_levels) != {"os", "o0"} or set(manifest_levels) != {"os", "o0"}:
        raise Refusal("manifest_drift", "levels")
    for level in ("os", "o0"):
        observed, pinned = record_levels[level], manifest_levels[level]
        cases = observed.get("cases") if isinstance(observed, dict) else None
        expected = pinned.get("cases") if isinstance(pinned, dict) else None
        if not isinstance(cases, list) or not isinstance(expected, list) or len(cases) != len(expected):
            raise Refusal("manifest_drift", level + " case count")
        keys = [(item.get("name"), item.get("level")) for item in cases if isinstance(item, dict)]
        expected_keys = [(item.get("name"), item.get("level")) for item in expected if isinstance(item, dict)]
        if len(keys) != len(cases) or len(set(keys)) != len(keys) or keys != expected_keys:
            raise Refusal("manifest_drift", level + " names or order")
        if [_case_input_outcome(item) for item in cases] != expected:
            raise Refusal("manifest_drift", level + " inputs or outcomes")
        summary = _summary_for(cases)
        if summary != observed.get("summary") or summary != pinned.get("first_run_summary"):
            raise Refusal("manifest_drift", level + " counts")
        floor = pinned.get("pass_floor")
        if type(floor) is not int or floor < 1 or summary["passed"] < floor:
            raise Refusal("pass_floor_drift", level)
        if any(item["status"] == "passed" and
               (not isinstance(item.get("repeat"), dict)
                or item["repeat"].get("chunk") == item["execution"].get("chunk")
                or item["repeat"].get("retired") != item["execution"].get("retired")
                or item["repeat"].get("state") != item["execution"].get("state")) for item in cases):
            raise Refusal("repeat_disagreement", level)
    return {"status": "accepted", "pass_floor_os": manifest_levels["os"]["pass_floor"],
            "pass_floor_o0": manifest_levels["o0"]["pass_floor"],
            "attempted_os": manifest_levels["os"]["first_run_summary"]["attempted"],
            "attempted_o0": manifest_levels["o0"]["first_run_summary"]["attempted"]}


def project_input_identities(runner):
    paths = ("tools/gcc_torture.py", "tools/gcc_torture_run.c",
             "tests/fixtures/sh4/torture_start.S", "tests/fixtures/sh4/torture.ld",
             "tests/fixtures/sh4/torture_stubs.c", "tests/fixtures/sh4/torture_stubs_selfcheck.c")
    result = {}
    for relative in paths:
        data = bounded_read(ROOT / relative, 2 * 1024 * 1024, "project_input")
        result[relative] = {"bytes": len(data), "sha256": sha256(data)}
    for header in sorted(PROJECT_INCLUDE_ROOT.glob("*.h")):
        relative = header.relative_to(ROOT).as_posix()
        data = bounded_read(header, MAX_SOURCE_BYTES, "project_input")
        result[relative] = {"bytes": len(data), "sha256": sha256(data)}
    binary = bounded_read(runner, 64 * 1024 * 1024, "runner")
    return result, {"bytes": len(binary), "sha256": sha256(binary)}


def preflight_command(args):
    scratch = scratch_root(args.scratch)
    value = preflight_inputs(args.archive, args.toolchain)
    try:
        result = {"schema": 1, "status": "preflight_passed", "archive": value["archive_identity"],
                  "archive_members": value["archive_members"], "archive_expanded_bytes": value["expanded_bytes"],
                  "toolchain": value["toolchain"]["identity"], "target": value["toolchain"]["target"],
                  "scratch": "ignored build-p18 storage"}
        print(json.dumps(result, sort_keys=True))
        return 0
    finally:
        value["tar"].close()


def _case_names(index):
    prefix = ROOT_NAME + "/" + EXECUTE_SUFFIX + "/"
    names = [name[len(prefix):] for name, member in index.items()
             if name.startswith(prefix) and "/" not in name[len(prefix):] and name.endswith(".c")
             and member.isfile()]
    if not names or len(names) != len(set(names)):
        raise Refusal("invalid_suite_inventory")
    return sorted(names)


def _classify_one_case(name, index, source_cache, tools, supports, runner, work_root, target):
    testcase = ROOT_NAME + "/" + EXECUTE_SUFFIX + "/" + name
    closure = source_closure(None, index, testcase, source_cache=source_cache)
    source = closure["archive"].get(testcase)
    records = []
    for level in ("os", "o0"):
        policy = (directive_policy(source, level, target) if source is not None else
                  {"flags": [], "factor": 1, "skip": None, "expected_failure": False})
        base = {"source_inputs": _source_input_metadata(closure), "missing_includes": closure["missing"],
                "policy": {"flags": policy["flags"], "timeout_factor": policy["factor"],
                           "expected_failure": policy["expected_failure"]}}
        skip = policy["skip"]
        if not skip and name == CONSTRUCTOR_NAME:
            skip = "needs_constructors"
        if not skip and testcase in closure["too_large"]:
            skip = "source_too_large"
        if not skip and closure["missing"]:
            skip = "needs_header"
        if skip:
            records.append({"name": name, "level": level, **base,
                            "status": "skipped", "outcome": skip})
            continue
        budget = BASE_GUEST_BUDGET * policy["factor"]
        with tempfile.TemporaryDirectory(prefix=".case-", dir=work_root) as temp_name:
            work = Path(temp_name)
            source_paths = write_private_sources(work, closure)
            source_path = source_paths[testcase]
            started = time.monotonic()
            try:
                compiled = compile_guest(work, source_path, tools, supports[level], policy["flags"])
                observed = execute_image(runner, compiled["image"], budget=budget, chunk=FIRST_CHUNK,
                                         timeout=CHILD_TIMEOUT)
            except Refusal as error:
                status, outcome = _classify_refusal(error)
                records.append({"name": name, "level": level, **base, "status": status,
                                "outcome": outcome, "duration_ms": int((time.monotonic() - started) * 1000)})
                continue
            first = _execution_snapshot(observed)
            image = {"bytes": len(compiled["image"]), "sha256": compiled["image_sha256"]}
            duration_ms = int((time.monotonic() - started) * 1000)
            if policy["expected_failure"]:
                if observed["outcome"] == "pass":
                    records.append({"name": name, "level": level, **base, "status": "failed",
                                    "outcome": "unexpected_pass", "image": image,
                                    "execution": first, "duration_ms": duration_ms})
                else:
                    records.append({"name": name, "level": level, **base, "status": "skipped",
                                    "outcome": "xfail:" + observed["outcome"], "image": image,
                                    "execution": first, "duration_ms": duration_ms})
                continue
            if observed["outcome"] != "pass":
                records.append({"name": name, "level": level, **base, "status": "failed",
                                "outcome": observed["outcome"], "image": image,
                                "execution": first, "duration_ms": duration_ms})
                continue
            if budget < 4 * observed["retired"]:
                records.append({"name": name, "level": level, **base, "status": "failed",
                                "outcome": "repeat_budget_conflict", "image": image,
                                "execution": first, "duration_ms": duration_ms})
                continue
            try:
                repeated = execute_image(runner, compiled["image"], budget=budget, chunk=REPEAT_CHUNK,
                                         timeout=CHILD_TIMEOUT)
                repeat = _execution_snapshot(repeated)
            except Refusal as error:
                status, outcome = _classify_refusal(error)
                records.append({"name": name, "level": level, **base, "status": "failed",
                                "outcome": "repeat_" + outcome, "image": image,
                                "execution": first, "repeat": None, "duration_ms": duration_ms})
                continue
            same_state = (repeated["retired"] == observed["retired"]
                          and repeat["state"] == first["state"]
                          and repeated["outcome"] == "pass")
            if not same_state:
                records.append({"name": name, "level": level, **base, "status": "failed",
                                "outcome": "repeat_disagreement", "image": image,
                                "execution": first, "repeat": repeat, "duration_ms": duration_ms})
            else:
                records.append({"name": name, "level": level, **base, "status": "passed",
                                "outcome": "pass", "image": image, "execution": first,
                                "repeat": repeat, "duration_ms": duration_ms})
    return records


def _lane_definition(jobs, source_cache):
    return {"levels": {"os": "-Os", "o0": "-O0"},
            "test_root": "gcc/testsuite/gcc.c-torture/execute",
            "base_flags": SAFE_BASE_FLAGS, "source_include_policy": "closed GCC testsuite closure and project torture headers",
            "link_flags": ["-nostdlib", "-nostartfiles", "-nodefaultlibs", "-Wl,--no-undefined"],
            "target": "sh-elf", "program_profile": PROGRAM_PROFILE,
            "guest_budget_base": BASE_GUEST_BUDGET, "max_timeout_factor": MAX_TIMEOUT_FACTOR,
            "first_chunk": FIRST_CHUNK, "repeat_chunk": REPEAT_CHUNK,
            "host_timeout_seconds": CHILD_TIMEOUT, "max_workers": jobs,
            "stack_reserve_bytes": STACK_BYTES,
            "archive_source_cache": {"files": source_cache["files"], "bytes": source_cache["bytes"],
                                     "max_bytes": MAX_ARCHIVE_SOURCE_CACHE_BYTES}}


def run_command(args):
    scratch = scratch_root(args.scratch)
    record_path = safe_record_path(args.record, scratch)
    value = preflight_inputs(args.archive, args.toolchain)
    tar, index = value["tar"], value["source_index"]
    tools = gcc_paths(value["toolchain"])
    runner = absolute(args.runner)
    try:
        project_inputs, runner_identity = project_input_identities(runner)
        names = _case_names(index)
        started = time.monotonic()
        with tempfile.TemporaryDirectory(prefix=".gcc-lane-", dir=scratch) as lane_name:
            lane_root = Path(lane_name)
            source_cache = build_archive_source_cache(value["archive"], index, lane_root / "archive-source")
            supports = {level: prepare_lane_support(lane_root, tools, level) for level in ("os", "o0")}
            controls = _run_stub_guest_controls(lane_root, tools, supports, runner)
            records_by_level = {"os": [], "o0": []}
            completed = 0
            with ThreadPoolExecutor(max_workers=args.jobs, thread_name_prefix="gcc-torture") as pool:
                futures = {pool.submit(_classify_one_case, name, index, source_cache, tools, supports,
                                       runner, lane_root, value["toolchain"]["target"]): name
                           for name in names}
                for future in as_completed(futures):
                    for item in future.result():
                        records_by_level[item["level"]].append(item)
                    completed += 1
                    if completed % 50 == 0 or completed == len(names):
                        print(json.dumps({"progress": "gcc_torture", "cases": completed,
                                          "total": len(names)}), file=sys.stderr, flush=True)
            for level in records_by_level:
                records_by_level[level].sort(key=lambda item: item["name"])
        summaries = {level: _summary_for(cases) for level, cases in records_by_level.items()}
        repeat_disagreements = any(item["outcome"] == "repeat_disagreement"
                                   for cases in records_by_level.values() for item in cases)
        repeat_budget_conflicts = any(item["outcome"] == "repeat_budget_conflict"
                                      for cases in records_by_level.values() for item in cases)
        core_identity = controls[0]["execution"]["core_identity"]
        if any(control["execution"]["core_identity"] != core_identity for control in controls):
            raise Refusal("runner_identity_changed")
        record = {"schema": 1, "status": "observed_complete", "archive": value["archive_identity"],
                  "toolchain": value["toolchain"]["identity"], "target": value["toolchain"]["target"],
                  "profile": PROGRAM_PROFILE, "lane": _lane_definition(args.jobs, source_cache),
                  "project_inputs": project_inputs, "host_runner": runner_identity,
                  "core_identity": core_identity, "controls": controls,
                  "levels": {level: {"summary": summaries[level], "cases": records_by_level[level]}
                             for level in ("os", "o0")},
                  "duration_seconds": round(time.monotonic() - started, 3),
                  "repeat_validation": ("failed" if repeat_disagreements else
                                        "passed_with_budget_conflicts" if repeat_budget_conflicts else "passed")}
        write_record(record_path, record)
        print(json.dumps({"status": record["status"], "record": record_path.relative_to(ROOT).as_posix(),
                          "duration_seconds": record["duration_seconds"], "levels": summaries,
                          "repeat_validation": record["repeat_validation"]}, sort_keys=True))
        if args.manifest:
            manifest = load_json_file(absolute(args.manifest), "manifest")
            accepted = check_record_data(record, manifest)
            print("PASS: gcc_torture manifest exact inputs and outcomes; floors os=%d o0=%d" %
                  (accepted["pass_floor_os"], accepted["pass_floor_o0"]))
        return 1 if repeat_disagreements else 0
    finally:
        tar.close()


def pin_manifest_command(args):
    record = load_json_file(absolute(args.record), "record")
    manifest = _manifest_from_record(record)
    destination = absolute(args.manifest)
    if destination.is_symlink() or destination.exists():
        raise Refusal("manifest_exists", "preserve existing pins and review updates explicitly")
    destination.parent.mkdir(parents=True, exist_ok=True)
    write_record(destination, manifest)
    print("PASS: gcc_torture pinned first-run floors os=%d o0=%d" %
          (manifest["levels"]["os"]["pass_floor"], manifest["levels"]["o0"]["pass_floor"]))
    return 0


def check_record_command(args):
    record = load_json_file(absolute(args.record), "record")
    manifest = load_json_file(absolute(args.manifest), "manifest")
    result = check_record_data(record, manifest)
    print("PASS: gcc_torture check-record exact cases=%d/%d floors os=%d o0=%d" %
          (result["attempted_os"], result["attempted_o0"], result["pass_floor_os"], result["pass_floor_o0"]))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    subparsers = parser.add_subparsers(dest="command", required=True)
    preflight = subparsers.add_parser("preflight")
    preflight.add_argument("--archive", required=True)
    preflight.add_argument("--toolchain", required=True)
    preflight.add_argument("--scratch", required=True)
    run = subparsers.add_parser("run")
    run.add_argument("--archive", required=True)
    run.add_argument("--toolchain", required=True)
    run.add_argument("--scratch", required=True)
    run.add_argument("--runner", required=True)
    run.add_argument("--level", choices=("both",), default="both")
    run.add_argument("--record", required=True)
    mode = run.add_mutually_exclusive_group(required=True)
    mode.add_argument("--observe", action="store_true")
    mode.add_argument("--manifest")
    run.add_argument("--jobs", type=int, choices=range(1, MAX_WORKERS + 1), default=MAX_WORKERS)
    pin = subparsers.add_parser("pin-manifest")
    pin.add_argument("--record", required=True)
    pin.add_argument("--manifest", required=True)
    check = subparsers.add_parser("check-record")
    check.add_argument("--record", required=True)
    check.add_argument("--manifest", required=True)
    args = parser.parse_args()
    try:
        if args.command == "preflight":
            return preflight_command(args)
        if args.command == "run":
            return run_command(args)
        if args.command == "pin-manifest":
            return pin_manifest_command(args)
        return check_record_command(args)
    except Refusal as error:
        print(json.dumps({"status": "refused", "reason": error.reason, "detail": error.detail}, sort_keys=True),
              file=sys.stderr)
        return 2
    except (OSError, tarfile.TarError, ValueError, KeyError, TypeError) as error:
        print(json.dumps({"status": "refused", "reason": "harness_refusal", "detail": type(error).__name__},
                         sort_keys=True), file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
