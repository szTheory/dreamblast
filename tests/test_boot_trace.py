"""Private boot-trace checker: the 0x8C0018EE loop's words, inputs, last write and verdict.

Usage: python3 -I tests/test_boot_trace.py PATH

The file is the private owner-local trace written by plan 45-03. The checker is path-generic and
asserts the trace carries the four instruction words at 0x8C0018E8-0x8C0018EE and their
disassembly, the high-water word 0x8C00198C, R15, R0-R3 and PR, the last write before the loop,
the verdict and the G1/DMA activity at the stop. It prints one CONTROL line per field group and a
final PASS line, and it is not a required CI suite: the trace is owner-local evidence and is never
a CI pass.

The four words are instruction encodings from the public SH-4 manual, not firmware content.
"""
import re
import sys
from pathlib import Path

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

FILE_CAP = 1048576
ADDRESSES = ('0x8C0018E8', '0x8C0018EA', '0x8C0018EC', '0x8C0018EE')
WORDS = ('0x63F6', '0x4210', '0x2036', '0x8BFB')
MNEMONICS = ('MOV.L @R15+', 'DT R2', 'MOV.L R3,@-R0', 'BF')
ROW = re.compile(r'^\|\s*(0x[0-9A-Fa-f]{8})\s*\|\s*(0x[0-9A-Fa-f]{4})\s*\|\s*([^|]+?)\s*\|$', re.M)
VERDICTS = ('count underflow', 'wrong R15', 'wrong caller', 'another traced cause')
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def text_of(path):
    data = Path(path).read_bytes()
    assert len(data) <= FILE_CAP, 'the trace exceeds the byte bound'
    return data.decode('utf-8', 'replace')


def normalized(address):
    """0x + uppercase hex digits, so a table row and a constant compare equal."""
    return '0x' + address[2:].upper()


def main():
    if len(sys.argv) != 2:
        print('usage: test_boot_trace.py PATH')
        return 2
    text = text_of(sys.argv[1])
    rows = ROW.findall(text)
    words = {normalized(address): (normalized(word), mnemonic.strip()) for address, word, mnemonic in rows}
    for address, word, mnemonic in zip(ADDRESSES, WORDS, MNEMONICS):
        key = normalized(address)
        assert key in words, 'the trace lacks the word at ' + address
        assert words[key][0] == normalized(word), (address, words[key][0])
        assert mnemonic in words[key][1], (address, words[key][1])
    control('words: the four words at 0x8C0018E8-0x8C0018EE match their disassembly')
    assert '0x8C00198C' in text, 'the trace lacks the high-water word'
    control('high-water: the trace names 0x8C00198C')
    for register in ('R15', 'R0', 'R1', 'R2', 'R3', 'PR'):
        assert register in text, 'the trace lacks ' + register
    control('registers: R15, R0-R3 and PR are recorded')
    lowered = text.lower()
    assert 'last write' in lowered, 'the trace lacks the last write'
    assert re.search(r'retired[= ]+\d+', lowered), 'the last write lacks its retired count'
    control('last-write: the last write and its retired count are recorded')
    assert 'verdict' in lowered, 'the trace lacks a verdict'
    assert any(verdict.lower() in lowered for verdict in VERDICTS), 'the verdict names no traced cause'
    control('verdict: one traced cause is named')
    for counter in ('g1_commands', 'dma_starts', 'dma_completions'):
        assert counter in text, 'the trace lacks ' + counter
    assert 'task-file' in lowered or 'task_file' in lowered, 'the trace lacks the task-file reads'
    control('g1-dma: the G1 command, task-file and DMA counters are recorded')
    print('PASS: boot_trace controls=%d' % controls)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
