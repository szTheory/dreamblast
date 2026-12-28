#!/usr/bin/env python3
"""Content check for a source tree or a directory of release assets.

"Sega code" cannot be detected in general, so this is the written rule set. Each rule has one reason name:

license_text           the license-screen sentence, in any letter case
boot_sector_signature  a file of 32 KiB or more with the boot hardware id at offset 0 or 0x10
firmware_name          a firmware dump file name (the names are chosen by us)
firmware_size          a binary of exactly the boot or flash image size (the sizes are chosen by us)
firmware_hash          a firmware, BIOS, flash or boot ROM key with a 32 or 64 character hexadecimal digest,
                       or a firmware image name and a digest on one line
game_name              a game identity key (game_title, game_name, disc_title, serial or serial_number) with a quoted value
disc_media             a disc image or disc index suffix
unlisted_binary        a binary that binary-allowlist.json does not list
digest_mismatch        a listed path with other bytes
private_locator        a private workspace or agent instruction name, in a path or in text
home_path              a home directory or macOS temporary directory path
credential             a full-shape access token or a private key block
unexpected_asset       an asset that is not a release asset name or is missing from SHA256SUMS
missing_asset          a release asset that is absent
checksum_mismatch      bytes that differ from SHA256SUMS, or a listed file that is absent
unsafe_member          an archive member that is absolute, climbs, links, is special, repeats, is not in normal form
                       or is oversized, or an archive that is not one plain gzip stream holding one tar

In an archive the text rules also apply to every member name, directories included, to the owner and extended header
fields and to the whole uncompressed tar.

Binary means a NUL byte in the first 8192 bytes or bytes that are not UTF-8. Text rules apply to the raw bytes of
binaries too. The check covers the files it is given, not any published history.

Every forbidden literal is built from fragments, so this file never matches its own scan. The importable functions
start no child process. Refusals name the rule and the relative path, never the matched content.

Exit status: 0 clean, 1 refused, 2 usage.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import posixpath
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zlib

SNAPSHOT_EXCLUDED = (
    'AGENTS' + '.md',
    'CLAUDE' + '.md',
    '.clau' + 'de/',
    'scripts/setup-plan' + 'ning.sh',
    'scripts/planning-' + 'commit.sh',
    'scripts/hooks/post-commit',
    'scripts/hooks/pre-push',
    'docs/releases/v0.10.md',
)
# Files the snapshot builder edits before it scans them.
SNAPSHOT_REWRITTEN = ('.gitignore',)

_LOCATORS = (
    'dreamblast-' + 'planning',
    '.plan' + 'ning',
    'setup-plan' + 'ning.sh',
    'planning-' + 'commit.sh',
    'AGENTS' + '.md',
    'CLAUDE' + '.md',
    '.clau' + 'de/',
)
_TEXT_RULES = (
    ('license_text', re.compile(rb'\s+'.join(
        [b'produced', b'by', b'or', b'under', b'license', b'from', b'sega', b'enterprises']), re.IGNORECASE)),
    # A firmware identity beside a digest. Both halves are fragmented, so this file never matches its own scan.
    ('firmware_hash', re.compile(
        rb'(?:^|["\'\s{,])["\']?[\w.-]*(?:firm' rb'ware|bi' rb'os|fla' rb'sh|boo' rb't[ _-]?ro' rb'm'
        rb'|(?<![A-Za-z])ro' rb'm)[\w.-]*(?:\s+[\w.-]+)?["\']?\s*:\s*["\']?'
        rb'(?:sha256\s*:\s*)?[0-9a-fA-F]{32}(?:[0-9a-fA-F]{32})?'
        rb'|[\w./-]*(?<![A-Za-z])(?:bi' rb'os|fla' rb'sh|firm' rb'ware|boo' rb't(?:[_-]?ro' rb'm)?)\.(?:bi' rb'n|ro' rb'm|im' rb'g)[^\n]{0,80}?'
        rb'(?<![0-9a-fA-F])[0-9a-fA-F]{32}(?:[0-9a-fA-F]{32})?(?![0-9a-fA-F])', re.IGNORECASE)),
    # A game identity key with a quoted value; anchored on the key, so a value that only names one stays clean.
    ('game_name', re.compile(
        rb'["\'](?:game_' rb'title|game_' rb'name|disc_' rb'title|ser' rb'ial(?:_' rb'number)?)["\']\s*:\s*'
        rb'["\'][^"\'\n]+["\']', re.IGNORECASE)),
    ('private_locator', re.compile(b'|'.join(re.escape(name.encode()) for name in _LOCATORS), re.IGNORECASE)),
    # A name character must follow, so a pattern written in source is not a hit.
    ('home_path', re.compile(rb'(?:/(?:Us' rb'ers|ho' rb'me)|/var/' rb'folders|(?<![A-Za-z0-9._}-])/ro' rb'ot)/'
                             rb'[^\x00-\x20/<>"\'`$%*{}()\[\]\\|?+^]')),
    ('credential', re.compile(
        rb'gh[pousr]_[A-Za-z0-9]{36}|github_pat_[A-Za-z0-9_]{82}'
        rb'|sk-(?:ant-|proj-|svcacct-)[A-Za-z0-9_-]{20,}|sk-[A-Za-z0-9]{48}'
        rb'|(?:AKIA|ASIA)[0-9A-Z]{16}|xox[baprs]-[A-Za-z0-9-]{10,}|AIza[0-9A-Za-z_-]{35}'
        rb'|-----BEGIN [A-Z ]*PRIVATE KEY-----')),
)
_HARDWARE_ID = b'SEGA ' + b'SEGAKATANA '
_BOOT_SECTOR_BYTES = 0x8000
_FIRMWARE_NAMES = frozenset(('dc_boot.bin', 'dc_flash.bin', 'dc_bios.bin', 'dc_nvmem.bin'))
_FIRMWARE_SIZES = frozenset((2097152, 131072))
_DISC_SUFFIXES = ('.gdi', '.cdi', '.chd', '.iso', '.cue')
_MEMBER_BYTES = 64 * 1024 * 1024
_ARCHIVE_BYTES = 256 * 1024 * 1024
_ALLOWLIST = Path(__file__).resolve().parent / 'release' / 'binary-allowlist.json'
_SUMS = 'SHA256SUMS'
_PLAIN_ASSETS = ('BOOT-SCOPE.md', _SUMS)
_TAG = r'(v[0-9]+\.[0-9]+(?:\.[0-9]+)?)'
_ARCHIVES = (
    ('library', re.compile(r'dreamblast-' + _TAG + r'-linux-x86_64\.tar\.gz')),
    ('player', re.compile(r'dreamblast-player-' + _TAG + r'-linux-x86_64\.tar\.gz')),
    ('libretro', re.compile(r'dreamblast-libretro-' + _TAG + r'-prerelease-linux-x86_64\.tar\.gz')),
)
_ELF, _AR = b'\x7fELF', b'!<arch>\n'


def snapshot_excluded(path):
    """Whether the public snapshot leaves this relative path out."""
    return any(path.startswith(entry) if entry.endswith('/') else path == entry for entry in SNAPSHOT_EXCLUDED)


def _allowlist():
    entries = json.loads(_ALLOWLIST.read_text(encoding='utf-8'))['entries']
    return {entry['path']: entry['sha256'] for entry in entries}


def _is_binary(data):
    if b'\0' in data[:8192]:
        return True
    try:
        data.decode('utf-8')
    except UnicodeDecodeError:
        return True
    return False


def _text_reasons(data):
    return [reason for reason, pattern in _TEXT_RULES if pattern.search(data)]


def _file_reasons(path, data, listed, build_output=False):
    """Every rule that applies to one file. `listed` is the allowlisted digest of this path, or None."""
    reasons = _text_reasons(os.fsencode(path) + b'\n' + data)
    name = path.rsplit('/', 1)[-1].lower()
    binary = _is_binary(data)
    specific = []
    if len(data) >= _BOOT_SECTOR_BYTES and _HARDWARE_ID in (data[:16], data[16:32]):
        specific.append('boot_sector_signature')
    if name in _FIRMWARE_NAMES:
        specific.append('firmware_name')
    if binary and len(data) in _FIRMWARE_SIZES:
        specific.append('firmware_size')
    if name.endswith(_DISC_SUFFIXES):
        specific.append('disc_media')
    reasons += specific
    if listed is not None:
        if hashlib.sha256(data).hexdigest() != listed:
            reasons.append('digest_mismatch')
    elif binary and not specific and not build_output:
        reasons.append('unlisted_binary')
    return reasons


def _unreadable(error):
    raise error


def _walk(root):
    found = []
    # Without onerror, a directory that cannot be listed is left out in silence.
    for directory, directories, files in os.walk(root, onerror=_unreadable):
        links = [name for name in directories if os.path.islink(os.path.join(directory, name))]
        directories[:] = [name for name in directories if name != '.git' and name not in links]
        for name in files + links:
            found.append(Path(directory, name).relative_to(root).as_posix())
    return sorted(found)


def scan_tree(root, files=None, source_tree=False):
    """Returns (reason, relative path) refusals for the given files of a tree, or for every file under it.

    source_tree skips only private_locator, and only on files the snapshot excludes or rewrites."""
    root = Path(root)
    allowlist = _allowlist()
    findings = []
    for path in _walk(root) if files is None else files:
        candidate = root / path
        if candidate.is_symlink():
            reasons = ['unsafe_member']
        else:
            reasons = _file_reasons(path, candidate.read_bytes(), allowlist.get(path))
        if source_tree and (snapshot_excluded(path) or path in SNAPSHOT_REWRITTEN):
            reasons = [reason for reason in reasons if reason != 'private_locator']
        findings.extend((reason, path) for reason in reasons)
    return findings


def _build_outputs(kind, tag):
    if kind == 'player':
        return {'dreamblast-player-%s-linux-x86_64/dreamblast-player' % tag: _ELF}
    if kind == 'libretro':
        return {'dreamblast_libretro.so': _ELF}
    outputs = {'lib/libdreamblast_%s.a' % name: _AR for name in ('core', 'disc', 'elf')}
    outputs['bin/dreamblast-disc-boot'] = _ELF
    return outputs


def _safe_members(tar):
    """The regular files of an archive, or (None, name) of the first member that must not be extracted."""
    seen, files, total = set(), [], 0
    for member in tar.getmembers():
        name = member.name
        total += member.size
        if (name.startswith('/') or '\\' in name or '..' in name.split('/') or name in seen
                or name == '.' or name != posixpath.normpath(name)
                or not (member.isreg() or member.isdir())
                or member.size > _MEMBER_BYTES or total > _ARCHIVE_BYTES):
            return None, name
        seen.add(name)
        if member.isreg():
            files.append(member)
    return files, None


def _tar_bytes(data):
    """The content of the one gzip stream an archive asset is, or None when the asset carries anything else."""
    # The extra, name and comment header fields are free text that the recipe never writes.
    if len(data) < 10 or data[3] & 0x1c:
        return None
    stream = zlib.decompressobj(wbits=31)
    raw = stream.decompress(data, _ARCHIVE_BYTES + 1)
    if not stream.eof or stream.unused_data or len(raw) > _ARCHIVE_BYTES:
        return None
    return raw


def _header_reasons(member):
    """The text rules over what a member's headers carry. A directory name keeps its slash for the rules."""
    fields = [member.name + ('/' if member.isdir() else ''), member.uname, member.gname]
    for key, value in member.pax_headers.items():
        fields += [key, value]
    return _text_reasons('\n'.join(fields).encode('utf-8', 'surrogateescape'))


def _scan_archive(asset, data, kind, tag, allowlist):
    """Members are read into memory, never written out; all of them are checked before any is read."""
    outputs = _build_outputs(kind, tag)
    findings = []
    try:
        raw = _tar_bytes(data)
        if raw is None:
            return [('unsafe_member', asset)]
        with tarfile.open(fileobj=io.BytesIO(raw), mode='r:') as tar:
            members, unsafe = _safe_members(tar)
            if members is None:
                return [('unsafe_member', asset + '!' + unsafe)]
            # The reader stops at the first end marker or bad header; nothing but zero blocks may follow it.
            if raw[tar.offset:].strip(b'\0'):
                return [('unsafe_member', asset)]
            for member in tar.getmembers():
                findings.extend((reason, asset + '!' + member.name) for reason in _header_reasons(member))
            for member in members:
                name = member.name
                content = tar.extractfile(member).read()
                listed = next((digest for path, digest in allowlist.items()
                               if name == path or name.endswith('/' + path)), None)
                magic = outputs.get(name)
                reasons = _file_reasons(name, content, listed, magic is not None and content.startswith(magic))
                findings.extend((reason, asset + '!' + name) for reason in reasons)
    except (tarfile.TarError, OSError, EOFError, zlib.error):
        return [('unsafe_member', asset)]
    findings = list(dict.fromkeys(findings))
    # Header bytes no parsed field exposes; a rule already reported against a member is not repeated.
    found = {reason for reason, _ in findings}
    findings.extend((reason, asset) for reason in _text_reasons(raw) if reason not in found)
    return findings


def _listed_sums(data):
    """Parses SHA256SUMS into {name: digest}; the flag reports a malformed or repeated line."""
    listed, broken = {}, False
    for line in data.decode('utf-8', errors='replace').splitlines():
        match = re.fullmatch(r'([0-9a-f]{64}) [ *](.+)', line)
        if match is None or match.group(2) in listed:
            broken = True
        else:
            listed[match.group(2)] = match.group(1)
    return listed, broken


def scan_artifacts(root):
    """Returns (reason, name) refusals for one release asset directory: three archives of one tag and two texts."""
    root = Path(root)
    allowlist = _allowlist()
    names = sorted(os.listdir(root))
    regular = [name for name in names if (root / name).is_file() and not (root / name).is_symlink()]
    findings = [('unexpected_asset', name) for name in names if name not in regular]

    archives = {}
    for name in regular:
        for kind, pattern in _ARCHIVES:
            match = pattern.fullmatch(name)
            if match:
                archives[name] = (kind, match.group(1))
    # The library archive names the release; an archive of another tag does not belong.
    tags = [tag for kind, tag in archives.values() if kind == 'library'] or [tag for _, tag in archives.values()]
    tag = sorted(tags)[-1] if tags else None
    archives = {name: value for name, value in archives.items() if value[1] == tag}
    accepted = [name for name in regular if name in archives or name in _PLAIN_ASSETS]
    findings += [('unexpected_asset', name) for name in regular if name not in accepted]
    present = {kind for kind, _ in archives.values()}
    findings += [('missing_asset', kind + ' archive') for kind, _ in _ARCHIVES if kind not in present]
    findings += [('missing_asset', name) for name in _PLAIN_ASSETS if name not in regular]

    contents = {name: (root / name).read_bytes() for name in regular}
    listed, broken = _listed_sums(contents.get(_SUMS, b''))
    if broken:
        findings.append(('checksum_mismatch', _SUMS))
    findings += [('checksum_mismatch', name) for name in listed if name not in regular and name in _PLAIN_ASSETS]

    for name in regular:
        data = contents[name]
        matches = True
        if name != _SUMS and _SUMS in regular:
            if name not in listed:
                if name in accepted:
                    findings.append(('unexpected_asset', name))
            elif hashlib.sha256(data).hexdigest() != listed[name]:
                findings.append(('checksum_mismatch', name))
                matches = False
        if name in archives:
            # Altered bytes are already refused and are not opened.
            if matches:
                findings += _scan_archive(name, data, archives[name][0], tag, allowlist)
        else:
            findings.extend((reason, name) for reason in _file_reasons(name, data, None))
    findings += [('checksum_mismatch', name) for name in listed if name not in regular and name not in _PLAIN_ASSETS]
    return findings


def _tracked_files(root):
    listed = subprocess.run(['git', '-C', str(root), 'ls-files', '-z'], capture_output=True, check=True).stdout
    paths = sorted(os.fsdecode(entry) for entry in listed.split(b'\0') if entry)
    return [path for path in paths if os.path.lexists(os.path.join(root, path))]


def _gitleaks(root, files):
    """Runs gitleaks on exactly the scanned files; returns passed, refused or unavailable."""
    tool = shutil.which('gitleaks')
    if tool is None:
        return 'unavailable'
    with tempfile.TemporaryDirectory(prefix='dreamblast-scan-') as scratch:
        for path in files:
            target = Path(scratch) / path
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / path, target, follow_symlinks=False)
        done = subprocess.run([tool, 'dir', scratch], capture_output=True, timeout=300, check=False)
    return 'passed' if done.returncode == 0 else 'refused'


def main(argv=None):
    parser = argparse.ArgumentParser(description='Release content check.')
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument('--tree', type=Path, help='scan a source tree')
    action.add_argument('--artifacts', type=Path, help='scan a release asset directory')
    action.add_argument('--list-excluded', action='store_true', help='print the paths the snapshot leaves out')
    parser.add_argument('--source-tree', action='store_true',
                        help='the tree is the source checkout: files the snapshot drops may name the workspace')
    options = parser.parse_args(argv)
    if options.source_tree and options.tree is None:
        parser.error('--source-tree needs --tree')
    if options.list_excluded:
        print('\n'.join(SNAPSHOT_EXCLUDED))
        return 0
    root = options.tree if options.tree is not None else options.artifacts
    if not root.is_dir():
        parser.error('not a directory: %s' % root)
    leaks = None
    if options.tree is not None:
        files = _tracked_files(root) if (root / '.git').exists() else _walk(root)
        if not files:
            parser.error('the tree holds no files')
        findings = scan_tree(root, files, options.source_tree)
        leaks = _gitleaks(root, [path for path in files if not (root / path).is_symlink()])
        print('gitleaks: ' + leaks)
    else:
        findings = scan_artifacts(root)
    for reason, path in findings:
        print('REFUSED %s %s' % (reason, path.encode('unicode_escape').decode('ascii')))
    if findings or leaks == 'refused':
        print('release_scan: refused')
        return 1
    print('release_scan: passed')
    return 0


if __name__ == '__main__':
    sys.exit(main())
