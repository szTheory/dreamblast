"""Generated-firmware plus generated-disc probe lane: one schema:2 observation and the build gate.

Usage: python3 -I tests/test_probe_lane.py <driver> <ON|OFF>

ON runs a probe-enabled driver against a generated 2 MiB BIOS, a generated 128 KiB flash and a
generated GDI disc. It asserts exactly one schema:2 line at stage BIOS-entry with the named
unsupported_opcode stop at the generated terminal word, two identical repeats, and classifier code 2
(unsupported_fpu_opcode, because the terminal F-nibble word is reported as an FPU opcode). It then
runs the BL=1 variant, whose reset SR.BL stays set, and asserts the named bl1_exception stop with
vector 0x160, the exact TRAPA pc and opcode, two identical repeats and the classifier's
bl1_exception code. The G1 lane runs the second generated program, which drives the security
checksum and two GD-DMA reads: the good disc reaches disc-read and IP.BIN with the security object
at state 3, the corrupt-trailer firmware reports state 2 with no DMA, and a bad-`SEGA SEGAKATANA`
disc stops at the declared mismatch terminal before IP.BIN. OFF runs a default driver and proves the
build gate refuses the retail option with the arguments reason on schema 1. Every input is generated
at run time inside a temporary directory; no owner firmware or disc enters the lane. The owner path
sentinel is composed from fragments so this tracked file carries no owner path literal and still
proves the observation carries none.
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))
import bios_image  # noqa: E402
import disc_image  # noqa: E402
import probe_classify  # noqa: E402
import verification  # noqa: E402

SEED = 2026
API_REVISION = verification.header_api_revision()
PROFILE = 'dreamcast-bios-disc-boot'
# Fragment-built so this tracked file never matches the tracked-tree path scan.
LOCAL_DOT = '.' + 'local/'
LOCAL_RETAIL = 'local/' + 'retail'
OWNER_HOME = '/' + 'Users' + '/'
SENTINEL = OWNER_HOME + 'owner' + '/' + LOCAL_RETAIL + '/' + 'index.tsv'
IDENTITY_KEYS = ('title', 'serial', 'disc_title', 'game_title', 'serial_number',
                 'disc_sha256', 'media_sha256', 'image_sha256')
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def g1_checksum(data):
    """An independent byte-wise 16-bit sum with the sticky 0x1104 fold, recomputed from the bytes."""
    accumulator = fold = 0
    for byte in data:
        spread = 0
        for bit in range(8):
            if byte & (1 << bit):
                spread |= 1 << (2 * bit)
        accumulator += spread ^ fold
        if accumulator > 0xFFFF:
            accumulator &= 0xFFFF
            fold ^= 0x1104
    return accumulator


def launch(driver, *arguments):
    """One driver launch; exactly one JSON line is required and no path is echoed."""
    done = subprocess.run([str(driver), *arguments], capture_output=True, text=True, timeout=60)
    lines = done.stdout.splitlines()
    assert len(lines) == 1, done.stdout
    return done.returncode, json.loads(lines[0]), done.stdout


def generated_firmware(directory):
    """The default generated firmware and its fault siblings; exact sizes and distinct digests."""
    firmware = bios_image.build(SEED)
    bios, flash = firmware.write(directory)
    assert bios.stat().st_size == 2097152 and flash.stat().st_size == 131072
    assert bios_image.build(SEED).digest() == firmware.digest()
    control('generated-firmware: a 2 MiB BIOS and a 128 KiB flash are seed-derived and repeatable')
    digests = {fault: bios_image.build(SEED, fault).digest() for fault in bios_image.FAULTS}
    assert len(set(digests.values())) == len(bios_image.FAULTS)
    for fault, (word_offset, words) in bios_image.FAULTS.items():
        image = bios_image.build(SEED, fault).bios
        for index, word in enumerate(words):
            at = (word_offset + index) * 2
            assert image[at:at + 2] == word.to_bytes(2, 'little'), (fault, word_offset, index)
    control('generated-faults: %d faults give %d distinct BIOS digests with their words at the declared offsets'
            % (len(bios_image.FAULTS), len(set(digests.values()))))
    pass_bios = bios_image.build(SEED).bios
    assert g1_checksum(pass_bios[:-2]) == int.from_bytes(pass_bios[-2:], 'little'), 'the trailer must match'
    control('checksum-trailer: the stored 0x1FFFFE trailer equals the recomputed byte-wise sum')
    corrupt = bios_image.build(SEED, 'corrupt_trailer')
    assert corrupt.bios[:-2] == pass_bios[:-2], 'the corrupt trailer must keep the pass body'
    assert int.from_bytes(corrupt.bios[-2:], 'little') == int.from_bytes(pass_bios[-2:], 'little') ^ 0xFFFF
    assert corrupt.digest() != bios_image.build(SEED).digest(), 'the corrupt trailer must be distinct'
    control('corrupt-trailer: the negative control differs only in the complemented trailer and its digest')
    factory = bios_image.build(SEED).flash
    assert factory[0x1A002] == 0x30 and factory[0x1A0A2] == 0x30, 'the jp country byte and its mirror'
    united = bios_image.build(SEED, region='us')
    assert united.flash[0x1A002] == 0x31 and united.digest() != bios_image.build(SEED).digest()
    control('flash-factory: the generated flash carries jp at 0x1A002 and its mirror; us changes the byte and digest')
    return bios, flash


def probe_on(driver, directory):
    bios, flash = generated_firmware(directory)
    gdi = disc_image.build(SEED, 'a').write(directory / 'disc')
    control('generated-disc: a generated GDI disc was written')
    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                '--flash-source', 'generated', '--disc', str(gdi), '--repeat', '2')
    assert code == 4, code
    assert report['schema'] == 2 and report['api_revision'] == API_REVISION, report
    assert report['profile'] == PROFILE and report['status'] == 'guest-stop', report
    assert report['stage'] == 'BIOS-entry' and report['stage_index'] == 1, report
    assert report['stage_history'] == [{'stage': 'firmware-mapped', 'retired': 0},
                                       {'stage': 'BIOS-entry', 'retired': 1}], report
    assert report['stop_name'] == 'unsupported_opcode' and report['pc'] == bios_image.STOP_PC, report
    assert report['opcode'] == 0xFFFF and report['retired'] > 0, report
    assert report['firmware'] == {'present': True, 'size_ok': True, 'flash': 'supplied',
                                  'source': 'generated', 'region': 'jp', 'state': 'valid'}, report
    control('firmware-identity: the passing observation records source generated, region jp and state valid')
    assert report['disc']['present'] is True, report
    assert report['events']['flash_reads'] == 0, report['events']
    control('probe-observation: one schema:2 line at BIOS-entry with unsupported_opcode at the terminal word')
    assert report['determinism'] == {'repeats': 2, 'identical': True}, report
    control('determinism: two repeats were identical')
    registry = probe_classify.load_registry(root / 'docs' / 'probe-reasons.json')
    verdict = probe_classify.classify(report, registry)
    assert verdict['code'] == 2 and verdict['name'] == 'unsupported_fpu_opcode', verdict
    assert verdict['stage'] == 'BIOS-entry', verdict
    assert probe_classify.entry_for_code(registry, 2)['name'] == 'unsupported_fpu_opcode'
    control('classifier: code 2 unsupported_fpu_opcode at BIOS-entry')
    assert SENTINEL not in text and LOCAL_DOT not in text and LOCAL_RETAIL not in text, text
    assert OWNER_HOME not in text, text
    assert 'fetch_fault' not in text, text
    for key in IDENTITY_KEYS:
        assert '"%s"' % key not in text, key
    control('output-scope: no path, title, serial or hash key in the observation')


def probe_bl1(driver, directory):
    """The BL=1 variant: the reset SR.BL stays set, so the TRAPA is a named bl1_exception stop."""
    firmware = bios_image.build(SEED, 'bl1_exception')
    bios, flash = firmware.write(directory / 'bl1')
    control('bl1-firmware: the BL=1 variant patches the BL-clear LDC with NOP')
    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                '--flash-source', 'generated', '--repeat', '2')
    assert code == 4, code
    assert report['schema'] == 2 and report['api_revision'] == API_REVISION, report
    assert report['profile'] == PROFILE and report['status'] == 'guest-stop', report
    assert report['stage'] == 'BIOS-entry' and report['stage_index'] == 1, report
    assert report['stage_history'] == [{'stage': 'firmware-mapped', 'retired': 0},
                                       {'stage': 'BIOS-entry', 'retired': 1}], report
    assert report['stop_name'] == 'bl1_exception', report
    assert report['pc'] == bios_image.BL1_TRAPA_PC, report
    assert report['opcode'] == bios_image.BL1_TRAPA_OPCODE, report
    assert report['fault_address'] == 0x160 and report['retired'] > 0, report
    assert report['detail'] == {'vector': 0x160, 'pc': bios_image.BL1_TRAPA_PC,
                                'opcode': bios_image.BL1_TRAPA_OPCODE}, report
    control('bl1-observation: stop bl1_exception with vector 0x160 and the exact TRAPA pc and opcode')
    assert report['determinism'] == {'repeats': 2, 'identical': True}, report
    control('bl1-determinism: two repeats were identical')
    registry = probe_classify.load_registry(root / 'docs' / 'probe-reasons.json')
    verdict = probe_classify.classify(report, registry)
    assert verdict['code'] == probe_classify.code_for_name(registry, 'bl1_exception'), verdict
    assert verdict['name'] == 'bl1_exception' and verdict['stage'] == 'BIOS-entry', verdict
    control('bl1-classifier: the bl1_exception code at BIOS-entry')
    assert SENTINEL not in text and LOCAL_DOT not in text and LOCAL_RETAIL not in text, text
    assert OWNER_HOME not in text, text
    for key in IDENTITY_KEYS:
        assert '"%s"' % key not in text, key
    control('bl1-output-scope: no path, title, serial or hash key in the observation')


def g1_lane(driver, directory):
    """The G1-driving program: stages 2/3 from DMA completions, the security object, and the two
    negative controls (a corrupt trailer and a disc whose IP header is wrong). The good run proves the
    header check passes and reaches the later terminal; the bad disc proves the predicate is not
    constant. Every input is generated here; the observations carry no owner data."""
    firmware = bios_image.build(SEED, program='g1')
    bios, flash = firmware.write(directory / 'g1')
    gdi = disc_image.build(SEED, 'a').write(directory / 'g1-disc')
    expected = g1_checksum(firmware.bios[:-2])
    code, good, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                              '--flash-source', 'generated', '--disc', str(gdi),
                              '--repeat', '2', '--stage-budget', 'BIOS-entry=8000000')
    assert code == 4, code
    assert good['status'] == 'guest-stop' and good['stage'] == 'IP.BIN', good
    assert good['stage_index'] == 3, good
    assert [item['stage'] for item in good['stage_history']] == [
        'firmware-mapped', 'BIOS-entry', 'disc-read', 'IP.BIN'], good['stage_history']
    assert good['stop_name'] == 'unsupported_opcode' and good['pc'] == bios_image.G1_MAIN_TERMINAL_PC, good
    assert good['events']['dma_starts'] == 2 and good['events']['dma_completions'] == 2, good['events']
    control('g1-program: the G1-driving program reaches disc-read and IP.BIN from two DMA completions')
    assert good['security'] == {'state': 3, 'computed': expected, 'expected': expected}, good['security']
    assert good['security']['computed'] == good['security']['expected']
    control('g1-security: SB_SECUR_STATE reads 3 and the recomputed sum equals the stored trailer')
    assert good['determinism'] == {'repeats': 2, 'identical': True}, good
    control('g1-determinism: two G1 repeats were identical')
    assert good['firmware']['source'] == 'generated' and good['firmware']['state'] == 'valid', good
    registry = probe_classify.load_registry(root / 'docs' / 'probe-reasons.json')
    verdict = probe_classify.classify(good, registry)
    assert verdict['code'] == probe_classify.code_for_name(registry, 'unsupported_fpu_opcode'), verdict
    assert verdict['stage'] == 'IP.BIN', verdict
    control('g1-classifier: the good run is a guest stop at IP.BIN, never a boot')

    corrupt = bios_image.build(SEED, 'corrupt_trailer', program='g1')
    cbios, cflash = corrupt.write(directory / 'g1-corrupt')
    code, bad, ctext = launch(driver, '--bios', str(cbios), '--flash', str(cflash),
                              '--flash-source', 'generated', '--disc', str(gdi),
                              '--repeat', '2', '--stage-budget', 'BIOS-entry=8000000')
    assert code == 4 and bad['status'] == 'guest-stop', bad
    assert bad['stage'] == 'BIOS-entry' and bad['stage_index'] == 1, bad
    assert 'disc-read' not in [item['stage'] for item in bad['stage_history']], bad['stage_history']
    assert bad['security']['state'] == 2, bad['security']
    assert bad['security']['computed'] != bad['security']['expected'], bad['security']
    assert bad['events']['dma_starts'] == 0 and bad['events']['dma_completions'] == 0, bad['events']
    control('corrupt-security: the corrupt trailer reports state 2 and never reaches disc-read')
    cverdict = probe_classify.classify(bad, registry)
    assert cverdict['code'] == probe_classify.code_for_name(registry, 'security_mismatch'), cverdict
    assert cverdict['name'] == 'security_mismatch' and cverdict['stage'] == 'BIOS-entry', cverdict
    assert cverdict['detail'] == {'security_state': 2, 'security_computed': bad['security']['computed'],
                                  'security_expected': bad['security']['expected']}, cverdict['detail']
    control('corrupt-classifier: the corrupt trailer classifies as security_mismatch with its detail keys')

    bad_disc = disc_image.build(SEED, 'a', fault='bad_hardware_id').write(directory / 'g1-bad-disc')
    code, synthetic, stext = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                    '--flash-source', 'generated', '--disc', str(bad_disc),
                                    '--repeat', '2', '--stage-budget', 'BIOS-entry=8000000')
    assert code == 4 and synthetic['status'] == 'guest-stop', synthetic
    assert synthetic['stage'] == 'disc-read' and synthetic['stage_index'] == 2, synthetic
    assert 'IP.BIN' not in [item['stage'] for item in synthetic['stage_history']], synthetic['stage_history']
    assert synthetic['stop_name'] == 'unsupported_opcode', synthetic
    assert synthetic['pc'] == bios_image.G1_MISMATCH_TERMINAL_PC, synthetic
    assert synthetic['security']['state'] == 3, synthetic['security']
    assert synthetic['events']['dma_completions'] == 1, synthetic['events']
    control('synthetic-disc: the bad-header disc stops at the declared mismatch terminal, never IP.BIN')
    assert synthetic['pc'] != good['pc'] and synthetic['retired'] < good['retired'], (synthetic, good)
    control('header-terminal: the good disc passes the header check and reaches a later, different terminal')
    for observation, raw in ((good, text), (bad, ctext), (synthetic, stext)):
        assert SENTINEL not in raw and LOCAL_DOT not in raw and LOCAL_RETAIL not in raw, raw
        assert OWNER_HOME not in raw, raw
        for key in IDENTITY_KEYS:
            assert '"%s"' % key not in raw, key
    control('g1-output-scope: no path, title, serial or hash key in the G1 observations')


def area_block():
    """The project-authored 32-byte area block at IP.BIN offset 0x3700; the narrowed variant drops letters."""
    disc = disc_image.build(SEED, 'a')
    block = disc.boot_sector[disc_image.AREA_OFFSET:disc_image.AREA_OFFSET + disc_image.AREA_BYTES]
    assert block[:3] == b'JUE' and block[3:] == b' ' * (disc_image.AREA_BYTES - 3), block
    narrowed = disc_image.build(SEED, 'a', area_regions='U')
    narrow = narrowed.boot_sector[disc_image.AREA_OFFSET:disc_image.AREA_OFFSET + disc_image.AREA_BYTES]
    assert narrow[:1] == b'U' and b'J' not in narrow and b'E' not in narrow, narrow
    control('area-block: the generated disc carries J, U and E at IP.BIN offset 0x3700; the narrowed disc carries U only')


def flash_controls(driver, directory):
    """The named flash refusals and the declared source: absent, blank, region mismatch, source required."""
    bios, flash = bios_image.build(SEED).write(directory / 'flash-case')
    gdi = disc_image.build(SEED, 'a').write(directory / 'flash-disc')
    code, report, text = launch(driver, '--bios', str(bios), '--disc', str(gdi))
    assert code == 3 and report['status'] == 'refused' and report['reason'] == 'flash_absent', report
    assert report['detail']['sub_reason'] == 'flash_absent', report
    control('flash-absent: a missing --flash is refused flash_absent')
    blank = directory / 'blank-flash.bin'
    blank.write_bytes(b'\xff' * 131072)
    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(blank),
                                '--flash-source', 'generated', '--disc', str(gdi))
    assert code == 3 and report['reason'] == 'flash_blank', report
    assert report['detail']['sub_reason'] == 'flash_blank', report
    assert report['stage'] is None and report['stage_history'] == [], report
    control('flash-blank: an erased flash is refused flash_blank')
    narrow = disc_image.build(SEED, 'a', area_regions='U').write(directory / 'narrow-disc')
    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                '--flash-source', 'generated', '--disc', str(narrow))
    assert code == 3 and report['reason'] == 'flash_region_mismatch', report
    assert report['detail']['sub_reason'] == 'flash_region_mismatch', report
    control('flash-region-mismatch: a single-region disc with a different flash region is refused flash_region_mismatch')
    code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash), '--disc', str(gdi))
    assert code == 3 and report['reason'] == 'arguments', report
    assert report['detail']['sub_reason'] == 'arguments', report
    control('flash-source-required: --flash without --flash-source is refused')
    for source in ('owner', 'generated'):
        code, report, text = launch(driver, '--bios', str(bios), '--flash', str(flash),
                                    '--flash-source', source, '--disc', str(gdi))
        assert code == 4, (source, code)
        assert report['firmware']['source'] == source, report
        assert report['firmware']['region'] == 'jp' and report['firmware']['state'] == 'valid', report
    control('flash-source: the declared owner and generated sources are each recorded')


def build_gate(driver, directory):
    code, report, text = launch(driver, '--bios', str(directory / 'bios.bin'))
    assert code == 3, code
    assert report['schema'] == 1 and report['status'] == 'refused', report
    assert report['stage'] == 'arguments' and report['reason'] == 'arguments', report
    assert SENTINEL not in text, text
    control('build-gate: the default build refuses the retail option with the arguments reason')


def main():
    assert len(sys.argv) == 3, 'usage: test_probe_lane.py <driver> <ON|OFF>'
    driver = Path(sys.argv[1]).resolve()
    gate = sys.argv[2].strip().upper()
    assert gate in ('ON', 'OFF'), gate
    with tempfile.TemporaryDirectory(prefix='dreamblast-probe-lane-') as temporary:
        directory = Path(temporary)
        if gate == 'ON':
            area_block()
            probe_on(driver, directory)
            probe_bl1(driver, directory)
            g1_lane(driver, directory)
            flash_controls(driver, directory)
        else:
            build_gate(driver, directory)
    print('PASS: probe_lane controls=%d' % controls)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
