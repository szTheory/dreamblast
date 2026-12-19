#!/usr/bin/env python3
"""Compare one release asset directory with its SHA256SUMS in both directions.

The directory must hold exactly the files the checksum file lists, and every listed
file must exist with the listed digest. The tool is read-only: it never writes,
follows a symbolic link, or reads outside the asset directory.

Exit 0 on a match, 1 on any refusal, 2 on a usage error.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import stat
import sys

# A checksum file is a few short lines; anything larger is not one this tool reads.
MAX_SUMS_BYTES = 1024 * 1024
CHUNK = 1024 * 1024
LINE = re.compile(r'([0-9a-f]{64}) [ *](.+)')


def _digest(path):
    hasher = hashlib.sha256()
    with open(path, 'rb') as stream:
        for block in iter(lambda: stream.read(CHUNK), b''):
            hasher.update(block)
    return hasher.hexdigest()


def _parse(text, sums_name):
    """Return ({name: digest}, [(reason, name)]). Mirrors the release scan's SHA256SUMS parser."""
    listed, findings = {}, []
    lines = text.splitlines()
    for line in lines:
        match = LINE.fullmatch(line)
        if match is None:
            findings.append(('malformed_line', line))
            continue
        digest, name = match.groups()
        if name in listed:
            findings.append(('duplicate_line', name))
            continue
        if name.startswith('/') or '..' in name.split('/') or '/' in name:
            findings.append(('unsafe_name', name))
            continue
        if name == sums_name:
            findings.append(('sums_lists_itself', name))
            continue
        listed[name] = digest
    if not lines:
        findings.append(('empty_sums', sums_name))
    return listed, findings


def _inspect(assets, sums_name):
    """Return (findings, listed_count) for one asset directory."""
    if not sums_name or '/' in sums_name or sums_name in ('.', '..'):
        return [('unsafe_name', sums_name)], 0
    assets = Path(assets)
    try:
        entries = sorted(os.listdir(assets))
    except OSError:
        return [('empty_sums', sums_name)], 0
    regular, other = set(), set()
    for name in entries:
        try:
            mode = os.lstat(assets / name).st_mode
        except OSError:
            other.add(name)
            continue
        if stat.S_ISREG(mode):
            regular.add(name)
        else:
            other.add(name)
    findings = []
    # The checksum file itself is never read through a link or a non-regular entry.
    if sums_name not in regular:
        findings.append(('empty_sums', sums_name))
        listed = {}
    else:
        try:
            with open(assets / sums_name, 'rb') as stream:
                data = stream.read(MAX_SUMS_BYTES + 1)
        except OSError:
            findings.append(('empty_sums', sums_name))
            listed = {}
        else:
            if len(data) > MAX_SUMS_BYTES:
                findings.append(('malformed_line', sums_name))
                listed = {}
            else:
                listed, parsed = _parse(data.decode('utf-8', errors='replace'), sums_name)
                findings.extend(parsed)
    # A symbolic link or any other non-regular entry is never followed or opened.
    for name in sorted(other):
        if name != sums_name:
            findings.append(('unlisted_file', name))
    for name, digest in sorted(listed.items()):
        if name in regular:
            try:
                actual = _digest(assets / name)
            except OSError:
                findings.append(('missing_file', name))
                continue
            if actual != digest:
                findings.append(('digest_mismatch', name))
        elif name not in other:
            findings.append(('missing_file', name))
    for name in sorted(regular):
        if name != sums_name and name not in listed:
            findings.append(('unlisted_file', name))
    return sorted(set(findings)), len(listed)


def check(assets, sums_name='SHA256SUMS'):
    """Return a sorted, de-duplicated list of (reason, name) refusals for one asset directory."""
    return _inspect(assets, sums_name)[0]


def main(argv=None):
    parser = argparse.ArgumentParser(description='Compare one release asset directory with its SHA256SUMS.')
    parser.add_argument('--assets', required=True, help='the release asset directory')
    parser.add_argument('--sums', default='SHA256SUMS', help='the checksum file name (default SHA256SUMS)')
    options = parser.parse_args(argv)
    assets = Path(options.assets)
    if not assets.is_dir():
        print('check_assets: not a directory: ' + options.assets, file=sys.stderr)
        return 2
    findings, listed = _inspect(assets, options.sums)
    if findings:
        for reason, name in findings:
            print('REFUSED %s %s' % (reason, name))
        print('check_assets: refused')
        return 1
    print('PASS: release assets match SHA256SUMS: %d listed files' % listed)
    return 0


if __name__ == '__main__':
    sys.exit(main())
