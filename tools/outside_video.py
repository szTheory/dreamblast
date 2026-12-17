#!/usr/bin/env python3
"""Install or fetch one public-domain video example, rebuild it with an original font stand-in, and run it.

Only the fetch action touches the network. Downloaded bytes are data: they are read under a byte cap and checked
against a pinned size and SHA-256 before they receive their final name. Local files are read the same way, under a
byte cap and without following links, and a destination must be a real directory that the repository ignores. Each
build and run works in its own temporary directory under the destination. Neither the downloaded source nor anything
assembled from it is committed or executed on the host; the pinned assembler runs under the bounded process helper.
The record holds only the URL, size, hashes, a short quotation, the tool identity, the recipe and the expectations."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import stat
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent


def load(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


outside = load('outside_program', 'tools/outside_program.py')
common = outside.common
Refusal = common.Refusal

RECORD = 'tests/fixtures/sh4/outside_video.json'
GLYPHS = 'tests/fixtures/sh4/outside_video_glyphs.json'
DEFAULT_DEST = 'build-outside-video'
DEFAULT_TOOLCHAIN = 'build-phase9'
VIDEO_PROFILE = 'dreamcast-direct-load-video'
SCENE_PROFILE = 'dreamcast-direct-load-scene'
SOURCE_CAP, PAGE_CAP, IMAGE_CAP, RAM_DUMP_CAP = 16384, 262144, 65536, 1048576
TOOL_TIMEOUT, RUN_DEADLINE, RETIRED_CAP = 60, 30, 4000000
GLYPH_COUNT, GLYPH_BYTES, BLANK_INDEX = 289, 36, 288
VECTOR, STUB, LITERAL, FONT = 0x8C0000B4, 0x8C0000B8, 0x8C0000C0, 0x8C0000E0
STUB_CODE = bytes([0x01, 0xD0, 0x0B, 0x00, 0x09, 0x00, 0x00, 0x00])  # mov.l @(1,pc),r0; rts; nop; pad
REF_ADDRESS = 0x8C010000
HEX_TOOLS = ('as', 'ld', 'objcopy', 'objdump')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def absolute(path):
    path = Path(path)
    return path if path.is_absolute() else ROOT / path


def record():
    return common.strict(absolute(RECORD))


def read_capped(path, cap, label):
    """One regular file read under a byte cap without following a link; a missing, linked or oversize file is a refusal."""
    try:
        descriptor = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    except OSError as error:
        raise Refusal('%s is missing or a link' % label) from error
    with os.fdopen(descriptor, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal('%s is not a regular file' % label)
        data = stream.read(cap + 1)
    if len(data) > cap:
        raise Refusal('%s is over its byte cap' % label)
    return data


def checked_dest(value):
    """The destination directory: not a link, not a file, and either outside the repository or ignored by it."""
    dest = outside.safe_dest(value)
    try:
        relative = dest.resolve().relative_to(ROOT)
    except ValueError:
        return dest
    if outside.git('check-ignore', '-q', '--', str(relative)).returncode != 0:
        raise Refusal('the destination is inside the repository and not ignored by it')
    return dest


def pin_problems(rec, address):
    """The recipe fields that the packer's constants and the computed code address must equal."""
    pins = (('image_base', VECTOR), ('stub_address', STUB), ('font_address', FONT), ('code_address', address))
    return ['recipe %s' % key for key, value in pins if int(rec['recipe'][key], 16) != value]


def pack_glyph(rows):
    out = bytearray()
    for index in range(0, 24, 2):
        word = 0
        for row in (rows[index], rows[index + 1]):
            word = (word << 12) | int(row.replace('.', '0').replace('#', '1'), 2)
        out += word.to_bytes(3, 'big')
    return bytes(out)


def font_table():
    art = common.strict(absolute(GLYPHS))
    table = bytearray()
    for index in range(GLYPH_COUNT):
        table += pack_glyph(art['glyphs'].get(str(index), art['decoy']))
    assert len(table) == GLYPH_COUNT * GLYPH_BYTES
    return bytes(table)


def code_address(table_length):
    end = FONT + table_length
    return (end + 15) & ~15


def host_image(code, address, wrong_pointer=False):
    table = font_table()
    out = bytearray()
    out += STUB.to_bytes(4, 'little') + STUB_CODE
    out += ((FONT + GLYPH_BYTES if wrong_pointer else FONT)).to_bytes(4, 'little')
    out += bytes(FONT - VECTOR - len(out)) + table
    out += bytes(address - VECTOR - len(out)) + code
    if len(out) > IMAGE_CAP:
        raise Refusal('host image over its cap')
    return bytes(out)



# ---- source files ------------------------------------------------------------------------------------------
def check_files(source, page, rec):
    if len(source) != rec['source']['size'] or sha(source) != rec['source']['sha256']:
        raise Refusal('source does not match its pin')
    if sha(page) != rec['page']['sha256']:
        raise Refusal('page does not match its pin')
    outside.page_check(page)


def place(dest, source, page):
    dest.mkdir(parents=True, exist_ok=True)
    for name, data in (('video.s', source), ('sw.html', page)):
        part = tempfile.NamedTemporaryFile(dir=dest, prefix='.part-', delete=False)
        try:
            with part:
                part.write(data)
            os.replace(part.name, dest / name)
        finally:
            if os.path.exists(part.name):
                os.unlink(part.name)


def action_install(args):
    rec = record()
    if not args.src:
        raise Refusal('install needs --from <directory>')
    src = Path(args.src)
    dest = checked_dest(args.dest)
    source, page = read_capped(src / 'video.s', SOURCE_CAP, 'video.s'), read_capped(src / 'sw.html', PAGE_CAP, 'sw.html')
    check_files(source, page, rec)
    place(dest, source, page)
    print('INSTALLED: source and page match their pins')


def action_fetch(args):
    rec = record()
    source = outside.fetch_bytes(rec['source']['url'], SOURCE_CAP)
    page = outside.fetch_bytes(rec['page']['url'], PAGE_CAP)
    check_files(source, page, rec)
    place(checked_dest(args.dest), source, page)
    print('FETCHED: source and page match their pins')


# ---- build -------------------------------------------------------------------------------------------------
def sections(objdump, elf):
    text = common.checked([objdump, '-h', elf], TOOL_TIMEOUT)
    found = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) >= 7 and parts[1] == '.text':
            found = {'size': int(parts[2], 16), 'vma': int(parts[3], 16)}
    return found


def build(args, work):
    """Builds the host image inside `work`, a fresh directory the caller owns and removes."""
    rec = record()
    dest = checked_dest(args.dest)
    try:
        source, page = read_capped(dest / 'video.s', SOURCE_CAP, 'video.s'), read_capped(dest / 'sw.html', PAGE_CAP, 'sw.html')
        check_files(source, page, rec)
    except Refusal as error:
        raise Refusal('source missing or mismatched: %s' % error)
    root = common.workspace(args.toolchain)
    identity = common.tool_id(root, TOOL_TIMEOUT)
    for name in HEX_TOOLS:
        if re.search(r'\b%s(?:\.|\s|$)' % re.escape(rec['tools']['binutils_version']), identity[name]['version']) is None \
                or identity[name]['sha256'] != rec['tools']['sha256'][name]:
            raise Refusal('tool identity differs from the pinned binutils')
    paths = common.tool_paths(root)
    obj, ref_elf, ref_bin = work / 'video.o', work / 'ref.elf', work / 'ref.bin'
    code_elf, code_bin = work / 'code.elf', work / 'code.bin'
    common.checked([paths['as'], '-little', '-o', obj, dest / 'video.s'], TOOL_TIMEOUT)
    common.checked([paths['ld'], '-EL', '-Ttext', '0x8c010000', '-o', ref_elf, obj],
                   TOOL_TIMEOUT)
    common.checked([paths['objcopy'], '-O', 'binary', '-j', '.text', ref_elf, ref_bin], TOOL_TIMEOUT)
    ref = read_capped(ref_bin, IMAGE_CAP, 'ref.bin')
    if len(ref) != rec['recipe']['reference_image_bytes'] or sha(ref) != rec['recipe']['reference_image_sha256']:
        print('NOT RUN: recipe not reproduced')
        raise SystemExit(1)
    address = code_address(GLYPH_COUNT * GLYPH_BYTES)
    problems = pin_problems(rec, address)
    if problems:
        raise Refusal('the packer differs from its recipe pins: %s' % ', '.join(problems))
    common.checked([paths['ld'], '-EL', '-Ttext', hex(address), '-o', code_elf, obj], TOOL_TIMEOUT)
    common.checked([paths['objcopy'], '-O', 'binary', '-j', '.text', code_elf, code_bin], TOOL_TIMEOUT)
    info = sections(paths['objdump'], code_elf)
    code = read_capped(code_bin, IMAGE_CAP, 'code.bin')
    if info.get('vma') != address or info.get('size') != len(ref) or len(code) != len(ref):
        print('NOT RUN: relink changed the text')
        raise SystemExit(1)
    for name, wrong in (('host.img', False), ('host-wrong-pointer.img', True)):
        (work / name).write_bytes(host_image(code, address, wrong))
    image = read_capped(work / 'host.img', IMAGE_CAP, 'host.img')
    if len(image) != rec['image']['bytes'] or sha(image) != rec['image']['sha256']:
        raise Refusal('host image differs from its pin')
    return {'image': image, 'address': address, 'dir': work, 'identity': identity}


def scratch(args):
    """A fresh private directory under the destination's work directory for one build and run."""
    work = checked_dest(args.dest) / 'work'
    if work.is_symlink() or (work.exists() and not work.is_dir()):
        raise Refusal('the work directory is a link or not a directory')
    work.mkdir(exist_ok=True)
    return tempfile.TemporaryDirectory(prefix='.build-', dir=work)


# ---- run ---------------------------------------------------------------------------------------------------
def invoke(runner, profile, image_path, size, entry, work, tag):
    first, again = work / (tag + '.vram'), work / (tag + '-reset.vram')
    for path in (first, again):
        if path.exists():
            path.unlink()
    result = common.execute([runner, '--profile', profile, '--image', image_path, '--size', size, '--load',
                             hex(VECTOR), '--entry', hex(entry), '--cap', RETIRED_CAP, '--vram-out', first,
                             '--vram-reset-out', again], RUN_DEADLINE)
    lines = [line for line in result.stdout.splitlines() if line.strip()]
    if result.returncode != 0 or not lines:
        raise Refusal('runner exit %d: %s' % (result.returncode, lines[-1] if lines else result.stderr[-200:]))
    report = json.loads(lines[-1])
    report['digest'] = sha(read_capped(first, RAM_DUMP_CAP, tag + '.vram'))
    report['reset_digest'] = sha(read_capped(again, RAM_DUMP_CAP, tag + '-reset.vram'))
    return report


def at_exit(report):
    return report['stop'] == 'fetch-fault' and report['fault_address'] == 0


def action_run(args):
    with scratch(args) as temporary:
        run_checks(args, build(args, Path(temporary)))


def run_checks(args, built):
    rec = record()
    work, entry = built['dir'], built['address']
    runner = absolute(args.runner)
    paths = {name: work / name for name in ('host.img', 'host-wrong-pointer.img')}
    first = invoke(runner, VIDEO_PROFILE, paths['host.img'], len(built['image']), entry, work, 'video')
    if args.expect == 'red':
        if at_exit(first):
            print('UNEXPECTED: declared exit before the Core change')
            raise SystemExit(1)
        print('RED: stop=%s pc=%s opcode=%s retired=%d' % (first['stop'], hex(first['pc']), hex(first['opcode']),
                                                          first['retired']))
        return
    expected = rec['expect']['vram_sha256']
    if not expected:
        raise Refusal('no expectation digest in the record')
    if not (at_exit(first) and at_exit(first['reset'])):
        raise Refusal('declared exit not reached in both runs')
    if first['digest'] != expected or first['reset_digest'] != expected:
        raise Refusal('VRAM digest differs from the expectation')
    wrong = invoke(runner, VIDEO_PROFILE, paths['host-wrong-pointer.img'], len(built['image']), entry, work, 'wrong')
    if wrong['digest'] == expected:
        raise Refusal('wrong-table-pointer control not rejected')
    scene = invoke(runner, SCENE_PROFILE, paths['host.img'], len(built['image']), entry, work, 'scene')
    if at_exit(scene):
        raise Refusal('scene profile control reached the declared exit')
    print('PASS: outside_video_run exit=fetch-fault pc=0 vram=%s reset=equal controls=2/2 rejected' % expected[:12])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('install', 'fetch', 'build', 'run'))
    parser.add_argument('--from', dest='src')
    parser.add_argument('--dest', default=DEFAULT_DEST)
    parser.add_argument('--toolchain', default=DEFAULT_TOOLCHAIN)
    parser.add_argument('--runner')
    parser.add_argument('--expect', choices=('red',))
    args = parser.parse_args(argv)
    try:
        if args.action == 'install':
            action_install(args)
        elif args.action == 'fetch':
            action_fetch(args)
        elif args.action == 'build':
            with scratch(args) as temporary:
                built = build(args, Path(temporary))
            print('BUILT: host image bytes=%d sha256=%s code=%s' % (len(built['image']), sha(built['image']),
                                                                  hex(built['address'])))
        else:
            if not args.runner:
                raise Refusal('run needs --runner')
            action_run(args)
    except Refusal as error:
        print('NOT RUN: %s' % error)
        return 1
    except OSError as error:
        print('NOT RUN: %s' % type(error).__name__)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
