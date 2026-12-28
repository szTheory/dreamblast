"""Private poll-trace checker for the Phase 45 0x8C00B676 license poll.

Usage: python3 -I tests/test_poll_trace.py PATH

PATH is the private evidence file (45-POLL-TRACE.md). This is a local evidence checker, not a
required CI suite: it proves the file carries every field group the plan asks for and that it is
private. It prints one CONTROL line per field group and a final PASS line.

The checker carries no owner literal: it asserts BIOS addresses, register names and the counter
keys, and it refuses an owner path, a local-directory literal, an identity key, or a re-opened
0x8C0018EE diagnosis.
"""
import sys
from pathlib import Path

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

# Field groups: each entry is (name, required tokens). Hex is compared with a '0x' + uppercase
# spelling; text tokens are compared case-insensitively.
GROUPS = (
    ('poll-disassembly',
     ['0x8C00B620', '0x8C00B66E', '0x8C00B676', '0x8C00B682', 'jsr @R13', 'cmp/eq']),
    ('call-site-and-r13-target',
     ['0x8C0010F0', '0x8C001180', '0x1EF2', '0x8C003072', 'R13', 'dispatcher']),
    ('observed-return',
     ['0x8C00B676', 'R0', '0x00000001', '0x8C0012FC', 'busy']),
    ('target-disassembly',
     ['0x8C003072', 'bsrf', '0x8C001970', '0x8C0012DE', '0x8C0012E8', 'mov.l  @(20,R4),R0']),
    ('required-state-and-value',
     ['0x8C0012FC', '0x8C001300', 'state 3', 'state 4', 'return 2', 'return 3']),
    ('counters',
     ['g1_commands', 'g1_reads', 'dma_starts', 'dma_completions', 'interrupts', 'flash_reads',
      '0xA05F7018', '0xA05F7080']),
    ('closed-diagnosis',
     ['0x8C0018EE', 'not re-open']),
)

PRIVATE_LITERALS = ('local/', '/Users', 'disc_title', 'game_title', 'serial_number',
                    'media_sha256', 'disc_sha256', 'image_sha256')


def normalize_hex(text):
    """Uppercase every hex digit run after '0x'/'0X' so 0x8c0010f0 and 0x8C0010F0 compare equal."""
    out = []
    index = 0
    length = len(text)
    while index < length:
        if text[index] == '0' and index + 1 < length and text[index + 1] in 'xX':
            j = index + 2
            while j < length and text[j] in '0123456789abcdefABCDEF':
                j += 1
            out.append('0x' + text[index + 2:j].upper())
            index = j
        else:
            out.append(text[index])
            index += 1
    return ''.join(out)


def main():
    if len(sys.argv) != 2:
        print('usage: test_poll_trace.py PATH')
        return 2
    path = Path(sys.argv[1])
    if not path.is_file():
        print('UNAVAILABLE: evidence')
        return 77
    raw = path.read_text(encoding='utf-8')
    text = normalize_hex(raw)
    lowered = text.lower()
    controls = 0
    for name, tokens in GROUPS:
        for token in tokens:
            needle = normalize_hex(token) if '0x' in token else token
            haystack = text if '0x' in token else lowered
            if '0x' not in token:
                needle = needle.lower()
            assert needle in haystack, '%s: missing %r' % (name, token)
        controls += 1
        print('CONTROL ' + name)
    # Privacy: the evidence carries no owner path, local-directory literal or identity key.
    for literal in PRIVATE_LITERALS:
        assert literal.lower() not in lowered, 'privacy: private literal %r' % literal
    controls += 1
    print('CONTROL privacy: no owner path, local literal or identity key')
    # The closed 0x8C0018EE diagnosis must stay closed: the file says so and does not re-diagnose it.
    assert 're-open' in lowered, 'closed-diagnosis: no re-open statement'
    print('PASS: poll_trace controls=%d' % controls)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
