#!/usr/bin/env python3
"""Portable checks for the video example record, glyph art, literals and the independent model.

No Core, no downloaded source and no assembled image is needed."""
import ast
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
RECORD = ROOT / 'tests/fixtures/sh4/outside_video.json'
GLYPHS = ROOT / 'tests/fixtures/sh4/outside_video_glyphs.json'
LITERALS = ROOT / 'tests/fixtures/sh4/outside_video_literals.json'
MODEL = ROOT / 'tools/outside_video_model.py'
CORE_CPU = ROOT / 'src/db_cpu.c'
HEX64 = re.compile(r'[0-9a-f]{64}\Z')
ALLOWED_IMPORTS = {'hashlib', 'json', 'pathlib', 'sys', 'argparse'}


def load_model():
    spec = importlib.util.spec_from_file_location('outside_video_model', MODEL)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def load_tool():
    spec = importlib.util.spec_from_file_location('outside_video_tool', ROOT / 'tools/outside_video.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def record_problems(rec):
    problems = []
    if set(rec) != {'schema', 'source', 'page', 'legal_effect', 'tools', 'recipe', 'image', 'expect', 'claim',
                    'not_claimed'}:
        return ['keys']
    if not HEX64.match(rec['source'].get('sha256', '')) or set(rec['source']) != {'url', 'size', 'sha256'}:
        problems.append('source pin')
    if set(rec['page']) != {'url', 'sha256', 'quote', 'phrases'}:
        problems.append('page keys')
    else:
        for phrase in ('is in the Public Domain', 'no copyright claim', 'no license that restricts its usage'):
            if phrase not in rec['page']['phrases'] or phrase not in rec['page']['quote']:
                problems.append('licence phrase ' + phrase)
    if rec['legal_effect'] != 'unknown in every jurisdiction':
        problems.append('legal effect')
    if rec['recipe'].get('wording') != 'assembled from the pinned source':
        problems.append('wording')
    if rec['claim'] != "output agrees with the declared model for this program's mode" or not rec['not_claimed']:
        problems.append('claim')
    if 'source_bytes' in rec or any(isinstance(v, (bytes, bytearray)) for v in rec.values()):
        problems.append('bytes')
    return problems


def glyph_problems(art):
    if not isinstance(art.get('rights'), str) or 'not traced, copied or reconstructed from any console ROM font' \
            not in art['rights']:
        return ['rights line']
    problems = []
    for name, rows in list(art['glyphs'].items()) + [('decoy', art['decoy'])]:
        if len(rows) != 24 or any(len(r) != 12 or set(r) - {'.', '#'} for r in rows):
            problems.append('shape ' + name)
    return problems


def group_record():
    rec = json.loads(RECORD.read_text())
    assert not record_problems(rec), record_problems(rec)
    assert rec['expect']['vram_bytes'] == 614400 and rec['recipe']['reference_image_bytes'] == 592
    assert HEX64.match(rec['image']['sha256']) and rec['image']['bytes'] <= 65536
    tool = load_tool()
    address = tool.code_address(tool.GLYPH_COUNT * tool.GLYPH_BYTES)
    assert rec['page']['phrases'] == list(tool.outside.PHRASES)  # the record and the page check name the same phrases
    assert tool.pin_problems(rec, address) == [], tool.pin_problems(rec, address)  # the packer's constants equal the recipe pins
    bad = json.loads(RECORD.read_text()); bad['recipe']['font_address'] = '0x8c0000e4'
    assert tool.pin_problems(bad, address) == ['recipe font_address']
    assert tool.pin_problems(rec, address + 16) == ['recipe code_address']
    bad = json.loads(RECORD.read_text()); bad['source']['bytes'] = 'x'
    assert record_problems(bad)
    bad = json.loads(RECORD.read_text()); bad['page']['phrases'].pop()
    assert record_problems(bad)
    bad = json.loads(RECORD.read_text()); bad['page']['quote'] = bad['page']['quote'].replace('no copyright claim', '')
    assert record_problems(bad)
    return 4


def group_glyphs():
    art = json.loads(GLYPHS.read_text())
    assert not glyph_problems(art), glyph_problems(art)
    assert art['width'] == 12 and art['height'] == 24
    assert sorted(art['glyphs'], key=int) == ['1', '12', '40', '68', '69', '76', '79', '82', '87', '288']
    assert all(set(r) == {'.'} for r in art['glyphs']['288'])
    asym = [k for k, rows in art['glyphs'].items() if any(r != r[::-1] for r in rows)]
    assert len(asym) >= 3, asym
    assert any('#' in r for r in art['decoy'])
    bad = dict(art); bad['rights'] = ''
    assert glyph_problems(bad)
    return 1


def core_tables():
    """The decode table rows and the video list as written in the Core source: (mask, match, flags) and (mask, match)."""
    text = CORE_CPU.read_text()
    body = re.search(r'static const db_row db_rows\[\] = \{(.*?)\n\};', text, re.S).group(1)
    rows = [(int(m, 16), int(v, 16), flags) for m, v, flags in re.findall(
        r'\{UINT16_C\((0x[0-9a-fA-F]+)\), UINT16_C\((0x[0-9a-fA-F]+)\), ([A-Z_| ]+), \d+U, DB_OP_\w+\}', body)]
    listed = re.search(r'video_rows\[\]\[2\] = \{(.*?)\};', text, re.S).group(1)
    pairs = [(int(m, 16), int(v, 16)) for m, v in re.findall(r'\{(0x[0-9a-fA-F]+), (0x[0-9a-fA-F]+)\}', listed)]
    return rows, pairs


def sweep_problems(rows, pairs, literal_pairs):
    """Every one of the 65,536 words, decoded the way the video profile builds its index: a scene row, or a program row that is
    on the video list. The extra words must be exactly those of the recorded admitted rows, and each recorded row must be one
    program row. Returns the problems found."""
    problems = []
    if sorted(pairs) != sorted(literal_pairs):
        problems.append('video list differs from the recorded admitted rows')
    if len(set(literal_pairs)) != len(literal_pairs):
        problems.append('duplicate admitted row')
    for pair in literal_pairs:
        found = [r for r in rows if (r[0], r[1]) == pair]
        if len(found) != 1 or 'DB_ROW_PROGRAM' not in found[0][2]:
            problems.append('admitted row %04x/%04x is not exactly one program row' % pair)
    scene = [(m, v) for m, v, flags in rows if 'DB_ROW_SCENE' in flags]
    listed = [(m, v) for m, v, flags in rows if 'DB_ROW_PROGRAM' in flags and (m, v) in set(pairs)]
    extra = 0
    for word in range(0x10000):
        in_scene = any(word & m == v for m, v in scene)
        in_video = in_scene or any(word & m == v for m, v in listed)
        expected = in_scene or any(word & m == v for m, v in literal_pairs)
        if in_video != expected:
            problems.append('word %04x: video decode differs from the recorded rows' % word)
        if in_video and not in_scene:
            extra += 1
    if extra == 0:
        problems.append('no program-only word is admitted')
    return problems


def group_literals():
    rows = json.loads(LITERALS.read_text())['rows']
    ids = [r['id'] for r in rows]
    assert len(ids) == len(set(ids))
    for r in rows:
        assert r['grade'] in ('listing', 'declared') and r['source'].strip(), r['id']
    values = {r['id']: r['value'] for r in rows}
    assert values['greeting-text'] == 'Hello, world!' and values['glyph-bytes'] == 36
    assert values['line-bytes'] == 2 * values['screen-width'] and values['vram-bytes'] == 640 * 480 * 2
    assert values['blank-index'] == 72 << 2 and values['font-vector'] == 0x8C0000B4
    assert all(r['mask'] & r['match'] == r['match'] for r in values['admitted-rows'])
    rows, pairs = core_tables()
    literal_pairs = [(r['mask'], r['match']) for r in values['admitted-rows']]
    assert len(rows) > 100 and len(literal_pairs) == 22 and len(pairs) == 22, (len(rows), len(pairs))
    assert not sweep_problems(rows, pairs, literal_pairs), sweep_problems(rows, pairs, literal_pairs)[:3]
    assert sweep_problems(rows, pairs + [(0xF00F, 0x3004)], literal_pairs)  # a 23rd listed row (DIV1) is caught
    assert sweep_problems(rows, pairs[:-1], literal_pairs)  # a dropped row is caught
    assert sweep_problems(rows, pairs, literal_pairs[:-1] + [(0xF00F, 0x3004)])  # a record row that is no listed row is caught
    return 1


def group_model(model):
    rec = json.loads(RECORD.read_text())
    data = model.render()
    assert len(data) == 614400 and data[:2] == b'\x00\x00'
    assert model.digest(data) == rec['expect']['vram_sha256']
    ink = [i for i in range(0, len(data), 2) if data[i:i + 2] == b'\xff\xff']
    assert ink and ink[0] // 2 // 640 >= 2 and max(i // 2 % 640 for i in ink) < 13 * 12
    return 1


def group_controls(model):
    expected = json.loads(RECORD.read_text())['expect']['vram_sha256']
    for name in model.CONTROLS:
        assert model.digest(model.control(name)) != expected, name
        print('CONTROL %s refused: digest differs' % name)
    return len(model.CONTROLS)


def independence_problems(text):
    problems = []
    for node in ast.walk(ast.parse(text)):
        names = [a.name.split('.')[0] for a in node.names] if isinstance(node, ast.Import) else \
            [(node.module or '').split('.')[0]] if isinstance(node, ast.ImportFrom) else []
        problems += [n for n in names if n not in ALLOWED_IMPORTS]
    if re.search(r'outside_video(?!_model|_glyphs|_literals)', text.replace('outside_video_model', '')):
        problems.append('image tool reference')
    return problems


def group_independence():
    text = MODEL.read_text()
    assert not independence_problems(text), independence_problems(text)
    with tempfile.TemporaryDirectory() as tmp:
        planted = Path(tmp) / 'planted.py'
        planted.write_text('import outside_video\n' + text)
        assert independence_problems(planted.read_text())
    return 1


def main():
    model = load_model()
    ran = [group_record, group_glyphs, group_literals, lambda: group_model(model)]
    for group in ran:
        group()
    controls = group_controls(model)
    group_independence()
    print('PASS: outside_video_model groups=%d controls=%d/%d rejected' % (len(ran) + 2, controls, controls))


if __name__ == '__main__':
    main()
