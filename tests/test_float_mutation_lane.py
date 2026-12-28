"""Mutation lane for the single-precision float Core text (stdlib only, run as python3 -I with asserts on).

Each mutant is an exact-once textual edit of a scratch copy of the Core (every Core source file and the internal
header), required to fail tests/test_float_literals.c, run with `--group <g>`, with a first stderr line starting
`FAIL group=<g>` for the group the table names. Only the literals suite judges a mutant: nothing else is compiled or
run, so the hand-written literals alone are shown to be able to fail, per group, for each named bug. A baseline
control shows the unmutated copy passes every group, and counted self-controls show that an anchor matching zero
times, an anchor matching twice, an edit that changes nothing, a comment-only edit, a one-ulp-wrong expected literal
in the suite copy, a mutant expected in the wrong group and the isolation of the lane are each judged correctly.
Mutated copies are compiled and run only inside private temporary directories; nothing is written in the repository
and no network is used. The generic functions live in tests/mutation_lane.py, loaded here by path.
Semantic truth stays in the C suite; this file only shows that its groups depend on each guarded rule."""
import argparse
import concurrent.futures
import importlib.util
from pathlib import Path
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
SUITE_NAME = 'tests/test_float_literals.c'
SWEEP_FIXTURE = 'tests/fixtures/sh4/float_sweep.inc'
FIXTURE_BOUND = 262144
GROUPS = ('fd-exception', 'rounding', 'denormal', 'nan', 'convert', 'compare', 'bits', 'fpscr', 'refusals', 'sweep-a', 'div',
          'sqrt', 'flush-grid', 'sweep-b', 'fmac', 'sweep-c', 'determinism')
EXPECTED_SELF_CONTROLS = 8
# An anchor of the shared round-and-pack tail that occurs twice (the two overflow results), for the two-matches control.
TWICE_ANCHOR = 'return sign | (rounding == 0U ? UINT32_C(0x7f800000) : UINT32_C(0x7f7fffff));'


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


# (id, anchor text, replacement, group that must catch it). Every anchor must occur exactly once in the Core, outside
# any comment, and the edited copy must compile without a warning.
FD_GATE = 'if ((machine->sr & DB_SR_FD) != 0U &&\n            (machine->program != 0U || machine->scene != 0U || machine->boot != 0U)) {'
FD_INDENT = ' ' * 16  # the statements inside the FD condition of db_cpu.c are indented by sixteen spaces
FD_ENTRY = 'machine->state.pc = enter_exception(machine, had_pending != 0U ? pc - 2U : pc, DB_VECTOR_GENERAL);'
FLUSH_RETURN = 'return (bits & UINT32_C(0x7f800000)) == 0U ? bits & UINT32_C(0x80000000) : bits;'
FTRC_FLUSH = 'else machine->fpul = fpu_trunc(flush_operand(*fr_register(machine, n)));'
MUTATIONS = [
    # rounding mode of FADD and FSUB ignored: round to nearest even is used under round toward zero
    ('rn-for-rz', 'flush_operand(kind == 1U ? b ^ UINT32_C(0x80000000) : b), fpscr & DB_FPSCR_RM)',
     'flush_operand(kind == 1U ? b ^ UINT32_C(0x80000000) : b), 0U)', 'rounding'),
    # operand flush skipped: a denormal operand is used as the value it carries
    ('dn-ignored', FLUSH_RETURN, 'return bits;', 'denormal'),
    # FPU-disable check bypassed: SR.FD never takes the exception
    ('fd-ignored', FD_GATE, 'if (0U && (machine->program != 0U || machine->scene != 0U || machine->boot != 0U)) {', 'fd-exception'),
    # a NaN result returned as the host-style pattern H'7FC00000 instead of the manual's H'7FBFFFFF
    ('host-nan-pattern', 'if (is_nan_bits(a) || is_nan_bits(b)) return DB_FPU_CANONICAL_NAN;',
     'if (is_nan_bits(a) || is_nan_bits(b)) return UINT32_C(0x7fc00000);', 'nan'),
    # the slot EXPEVT value H'820 replaced by H'800
    ('fd-slot-expevt', '#define DB_EXPEVT_FPU_DISABLE_SLOT UINT32_C(0x820)',
     '#define DB_EXPEVT_FPU_DISABLE_SLOT UINT32_C(0x800)', 'fd-exception'),
    # FLOAT ignores the FPSCR rounding mode
    ('float-rm-ignored', 'fpu_from_int(machine->fpul, machine->fpscr & DB_FPSCR_RM)', 'fpu_from_int(machine->fpul, 0U)', 'rounding'),
    # FTRC of a denormal not flushed: the operand reaches the conversion as it is, and a denormal then reads as nonzero
    ('ftrc-denormal-unflushed', 'fpu_trunc(flush_operand(*fr_register(machine, n)))',
     'fpu_trunc(*fr_register(machine, n)) | (((*fr_register(machine, n) & UINT32_C(0x7f800000)) == 0U && '
     '(*fr_register(machine, n) & UINT32_C(0x007fffff)) != 0U) ? 1U : 0U)', 'denormal'),
    # FTRC of a NaN returns H'7FFFFFFF instead of H'80000000
    ('ftrc-nan-default', 'if (exponent == 255U && (bits & UINT32_C(0x7fffff)) != 0U) return UINT32_C(0x80000000);',
     'if (exponent == 255U && (bits & UINT32_C(0x7fffff)) != 0U) return UINT32_C(0x7fffffff);', 'nan'),
    # FTRC saturation bound one exponent step too high
    ('ftrc-sat-off-by-one', 'if (exponent >= 158U) return', 'if (exponent >= 159U) return', 'convert'),
    # FCMP/GT as greater-or-equal
    ('fcmp-gt-as-ge', 'return (a >> 31U) != 0U ? a < b : a > b;', 'return (a >> 31U) != 0U ? a <= b : a >= b;', 'compare'),
    # FNEG leaves the register unchanged
    ('fneg-noop', 'second ? *reg & UINT32_C(0x7fffffff) : *reg ^ UINT32_C(0x80000000);', 'second ? *reg & UINT32_C(0x7fffffff) : *reg;', 'bits'),
    # a batch A form (FTRC) sets the inexact flag in the FPSCR with a plain or-assignment (the clear-flag literals of the
    # fpscr group run with every flag and cause bit clear, so a pure set is visible there)
    ('form-sets-flag', FTRC_FLUSH,
     'else { machine->fpul = fpu_trunc(flush_operand(*fr_register(machine, n))); machine->fpscr |= UINT32_C(0x00000004); }', 'fpscr'),
    # FMAC: the product is rounded to binary32 by the shared multiply before the add, so the sum rounds a second time
    ('fmac-two-roundings', 'x = product << (60U - top)',
     'x = (uint64_t)((fpu_mul(a, b, rounding) & UINT32_C(0x7fffff)) | UINT32_C(0x800000)) << 37U', 'fmac'),
    # FMAC: a nonzero addend is never added, the rounded product alone is the result
    ('fmac-addend-dropped', 'if ((c & UINT32_C(0x7fffffff)) == 0U) return round_pack(sign, scale, product, 0U, rounding);',
     'if (1U) return round_pack(sign, scale, product, 0U, rounding);', 'fmac'),
    # FSQRT ignores the FPSCR rounding mode
    ('fsqrt-rm-ignored', 'fpu_sqrt(flush_operand(*fr_register(machine, n)), machine->fpscr & DB_FPSCR_RM)',
     'fpu_sqrt(flush_operand(*fr_register(machine, n)), 0U)', 'sqrt'),
    # FSQRT of negative zero returns positive zero
    ('fsqrt-negzero-as-positive', 'if ((a & UINT32_C(0x7fffffff)) == 0U || a == UINT32_C(0x7f800000)) return a;',
     'if ((a & UINT32_C(0x7fffffff)) == 0U) return 0U;\n    if (a == UINT32_C(0x7f800000)) return a;', 'sqrt'),
    # FDIV by a zero divisor gives a positive infinity whatever the operand signs
    ('fdiv-zero-divisor-sign', 'if (a_infinite || b_zero) return sign | UINT32_C(0x7f800000);',
     'if (a_infinite || b_zero) return (b_zero ? 0U : sign) | UINT32_C(0x7f800000);', 'div'),
    # FDIV ignores the FPSCR rounding mode
    ('fdiv-rm-ignored', 'fpu_div(flush_operand(a), flush_operand(b), fpscr & DB_FPSCR_RM)',
     'fpu_div(flush_operand(a), flush_operand(b), 0U)', 'div'),
    # the flush rule taken the other way: a value below the smallest normal is flushed before it is rounded, so a value
    # that rounds up to the smallest normal on the denormal grid becomes zero (killed by the flush edge literals, which
    # are the group flush-grid)
    ('flush-before-rounding', 'if (exponent > 127) return sign |',
     'if (exponent < -126) return sign;\n    if (exponent > 127) return sign |', 'flush-grid'),
    # the earlier flush rule: round to 24 significant bits first, then flush what is still denormal (killed by the manual
    # worked example, which expects the smallest normal value)
    ('flush-after-rounding', 'const int32_t grid = exponent < -126 ? -126 : exponent;',
     'if (exponent < -127) return sign;\n    const int32_t grid = exponent;', 'flush-grid'),
    # the FPU-disable entry counted as one retired instruction of the run budget: a run split at the fault retires one real
    # instruction fewer than it was asked for (killed by the determinism group, which requires every run to retire exactly
    # its budget and the machine to hold the sum of the budgets)
    ('fd-entry-consumes-budget', FD_ENTRY, FD_ENTRY + ' ++result.retired;', 'determinism'),
    # the saved instruction address of a fault in a delay slot taken as the slot address itself: the manual saves the
    # preceding delayed branch (a fifth element names the case that must fire, not only the group)
    ('fd-slot-spc', 'enter_exception(machine, had_pending != 0U ? pc - 2U : pc, DB_VECTOR_GENERAL)',
     'enter_exception(machine, pc, DB_VECTOR_GENERAL)', 'fd-exception', 'fd-slot-fadd-after-taken-branch'),
    # the pending branch left set when the exception is entered from a slot: the handler's first word then runs as a slot
    ('fd-slot-pending-kept',
     'machine->state.pending_branch = 0U;\n' + FD_INDENT + 'machine->state.branch_target = 0U;\n' + FD_INDENT +
     'machine->state.pc = enter_exception(machine, had_pending',
     'machine->state.branch_target = 0U;\n' + FD_INDENT + 'machine->state.pc = enter_exception(machine, had_pending',
     'fd-exception', 'fd-slot-fadd-after-taken-branch'),
    # SR.BL already set no longer stops the run inside the FD gate: the exception is entered instead
    ('fd-bl-no-stop',
     'if ((machine->sr & DB_SR_BL) != 0U) {\n                    if (machine->boot != 0U) {\n                        result.stop = DB_STOP_BL1_EXCEPTION;\n                        result.fault_address = had_pending != 0U ? DB_EXPEVT_FPU_DISABLE_SLOT : DB_EXPEVT_FPU_DISABLE;\n                        break;\n                    }\n                    result.stop = DB_STOP_UNSUPPORTED_OPCODE;\n                    break;\n                }',
     'if (0U) { }', 'fd-exception', 'fd-block-bit-set-stays-unsupported'),
    # the decoded-FPU-row clause narrowed to words with the F prefix: the status register forms (LDS, STS, LDS.L, STS.L of
    # FPUL and FPSCR) escape the exception
    ('fd-row-clause-f-only', '(fd_row != 0U && db_rows[fd_row - 1U].op == DB_OP_FPU)',
     '(fd_row != 0U && db_rows[fd_row - 1U].op == DB_OP_FPU && (opcode & UINT16_C(0xf000)) == UINT16_C(0xf000))',
     'fd-exception', 'fd-lds-fpscr'),
    # the word H'FFFD no longer excluded from the F-prefix test, so it takes the exception like any other F word
    ('fd-fffd-faults', '(opcode >= UINT16_C(0xf000) && opcode != UINT16_C(0xfffd))', '(opcode >= UINT16_C(0xf000))',
     'fd-exception', 'fd-fffd-is-not-an-fpu-instruction'),
    # FCMP/EQ taken as an ordering on the raw words: a smaller word then compares equal
    ('fcmp-eq-as-ordering', '(a == b || ((a | b) & UINT32_C(0x7fffffff)) == 0U)', '(a <= b || ((a | b) & UINT32_C(0x7fffffff)) == 0U)',
     'compare', 'compare-eq-different'),
    # a quotient above the largest finite value overflows to infinity under round toward zero as well
    ('fdiv-overflow-rz-infinite',
     'if (exponent > 127) return sign | (rounding == 0U ? UINT32_C(0x7f800000) : UINT32_C(0x7f7fffff));',
     'if (exponent > 127) return sign | UINT32_C(0x7f800000);', 'div', 'div-overflow-rz'),
    # FMAC: the sticky unit is not taken off a subtraction, so a far-away addend leaves the product unchanged
    ('fmac-sticky-unit', 'x = x_sign == y_sign ? x + y : x - y - sticky;', 'x = x_sign == y_sign ? x + y : x - y;',
     'fmac', 'fmac-model-gap-product-above-by-62-rz'),
]
EXPECTED_MUTANTS = 29

# The mutant that the group-mismatch control runs in a group other than the one the table names.
CONTROL_MUTATION = ('dn-ignored', FLUSH_RETURN, 'return bits;', 'denormal')
COMMENT_ONLY = ('comment-only',
                '/* DN=1 operand rule: a denormal acts as a zero of its own sign. */',
                '/* DN=1 operand rule: a denormal acts as a zero of its sign. */',
                'denormal')
# A suite-text edit: the expected FADD result of one ulp is made one ulp wrong; the unmutated Core must fail it.
LITERAL_MUTATION = ('one-ulp-literal', '{{0,0x3F800001},{1,0x33C00000}}', '{{0,0x3F800002},{1,0x33C00000}}', 'rounding')
# Names of the vector judge and its reference data, which the lane must never run or read; written in pieces so that this file does not contain them whole.
FORBIDDEN = ('vec' + 'tors.py', 'vector' + '_judge', 'vector' + '-judge', 'cor' + 'pus', 'build-' + 'vectors')


class Recorder:
    """Wraps the artifact helper and keeps every command line that the lane runs."""

    def __init__(self, artifact):
        self.artifact = artifact
        self.commands = []

    def execute(self, command, timeout):
        self.commands.append(' '.join(str(part) for part in command))
        return self.artifact.execute(command, timeout=timeout)


def isolation_errors(sources, commands):
    """Names of the vector judge or its reference data found in a lane source text or in a command line, as error strings."""
    found = []
    for label, text in list(sources.items()) + [('command', ' '.join(commands))]:
        for name in FORBIDDEN:
            if name in text:
                found.append('the %s names %s' % (label, name))
    return found


def float_lane(args):
    lane = module('mutation_lane', ROOT / 'tests/mutation_lane.py')
    recorder = Recorder(module('compiled_artifact', ROOT / 'tools/compiled_artifact.py'))
    cc = str(args.cc)
    includes = (lane.absolute(args.include), lane.absolute(args.generated))
    core = lane.load_core(args.core)
    suite = lane.read_text(lane.absolute(args.suite), lane.SUITE_BOUND)
    fixtures = {SWEEP_FIXTURE: lane.read_text(ROOT / SWEEP_FIXTURE, FIXTURE_BOUND)}
    assert len({item[0] for item in MUTATIONS}) == EXPECTED_MUTANTS == len(MUTATIONS), 'mutant ids are not unique or not counted'
    assert all(item[3] in GROUPS for item in MUTATIONS), 'a mutant names a group that the suite does not have'
    assert all(len(item) in (4, 5) for item in MUTATIONS), 'a table row has four or five elements'
    assert recorder.commands == [], 'the recorder starts empty'
    with tempfile.TemporaryDirectory(prefix='dreamblast-float-lane-') as scratch:
        parent = Path(scratch)

        def mutant(item, run_group=None):
            return lane.run_mutant(recorder, cc, includes, parent, core, suite, item, SUITE_NAME, fixtures, run_group)

        # baseline control: the unmutated copy compiles and passes every group, so a broken environment cannot look like kills
        tree = lane.make_tree(parent, core, suite, SUITE_NAME, fixtures)
        built, ran = lane.compile_and_run(recorder, cc, includes, tree, [], SUITE_NAME)
        assert built.returncode == 0, 'baseline did not compile: ' + built.stderr[-400:]
        assert built.stderr.strip() == '', 'baseline compiled with a warning: ' + built.stderr[-400:]
        assert ran.returncode == 0 and 'PASS: float_literals' in ran.stdout, 'baseline suite failed: ' + ran.stderr[-400:]
        print('BASELINE unmutated copy passes every float_literals group')
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            outcomes = list(pool.map(mutant, MUTATIONS))
        killed = sum(1 for outcome, _ in outcomes if outcome == 'killed')
        for item, (outcome, first) in zip(MUTATIONS, outcomes):
            assert str(parent) not in first, 'lane error: the first failing line of %s still names the scratch tree' % item[0]
            print('MUTANT %s %s by group %s' % (item[0], outcome, item[3]))
            print('FIRST-FAILURE %s %s' % (item[0], first))
        assert killed == EXPECTED_MUTANTS, 'survivors: ' + ', '.join(item[0] for item, (outcome, _) in zip(MUTATIONS, outcomes) if outcome != 'killed')
        # lane self-controls, counted: each is rejected for its own reason
        selfs = 0
        for label, fragment, action in (
                ('zero-matches', 'matches 0 times', lambda: lane.apply_mutation(core, 'no such anchor in the core', 'x')),
                ('two-matches', 'matches 2 times', lambda: lane.apply_mutation(core, TWICE_ANCHOR, TWICE_ANCHOR + ' /* twice */')),
                ('unchanged-text', 'does not change the text', lambda: lane.apply_mutation(core, CONTROL_MUTATION[1], CONTROL_MUTATION[1]))):
            try:
                action()
            except AssertionError as error:
                assert fragment in str(error), 'self-control %s rejected for the wrong reason: %s' % (label, error)
                print('SELF-CONTROL %s rejected: %s' % (label, str(error)))
                selfs += 1
            else:
                raise RuntimeError('Lane accepted incorrect ' + label)
        assert mutant(COMMENT_ONLY)[0] == 'survived', 'a comment-only edit must be reported as survived'
        print('SELF-CONTROL comment-only rejected: the edit changes text only, the copy survives and is not counted as a kill')
        selfs += 1
        # a one-ulp-wrong expected literal in the suite copy: the unmutated Core must fail it in its own group
        wrong_suite = lane.apply_mutation({'suite': suite}, LITERAL_MUTATION[1], LITERAL_MUTATION[2])['suite']
        outcome, first = lane.judge(recorder, cc, includes, parent, core, wrong_suite, LITERAL_MUTATION[0], LITERAL_MUTATION[3],
                                    LITERAL_MUTATION[3], SUITE_NAME, fixtures)
        assert outcome == 'killed' and 'group=rounding' in first, 'a one-ulp-wrong literal must fail its group'
        print('SELF-CONTROL one-ulp-literal rejected: an expected literal one ulp wrong fails group %s' % LITERAL_MUTATION[3])
        selfs += 1
        # group mismatch: the mutant fails in its own group, the table names another one
        try:
            lane.run_mutant(recorder, cc, includes, parent, core, suite, ('dn-ignored',) + CONTROL_MUTATION[1:3] + ('rounding',),
                            SUITE_NAME, fixtures, run_group=CONTROL_MUTATION[3])
        except AssertionError as error:
            assert 'instead of a failure in group rounding' in str(error), 'group-mismatch rejected for the wrong reason: %s' % error
            print('SELF-CONTROL group-mismatch rejected: a failure in group %s is a lane error when the table names group rounding' % CONTROL_MUTATION[3])
            selfs += 1
        else:
            raise RuntimeError('Lane accepted incorrect group-mismatch')
        # case mismatch: the mutant fails in its own group but under another case than the table names
        try:
            lane.run_mutant(recorder, cc, includes, parent, core, suite, CONTROL_MUTATION + ('no-such-case',), SUITE_NAME, fixtures)
        except AssertionError as error:
            assert 'but not by case no-such-case' in str(error), 'case-mismatch rejected for the wrong reason: %s' % error
            print('SELF-CONTROL case-mismatch rejected: a kill in group %s under another case is a lane error when the table names a case' % CONTROL_MUTATION[3])
            selfs += 1
        else:
            raise RuntimeError('Lane accepted incorrect case-mismatch')
        # isolation: nothing the lane read or ran names the vector judge or its reference data, and the scan sees one when it is present
        sources = {'lane source': Path(__file__).read_text(encoding='utf-8'),
                   'shared source': (ROOT / 'tests/mutation_lane.py').read_text(encoding='utf-8')}
        assert isolation_errors(sources, recorder.commands) == [], 'the lane names the vector judge or its reference data: %s' % isolation_errors(sources, recorder.commands)
        planted = isolation_errors({'lane source': 'x'}, ['python3 tools/' + FORBIDDEN[0] + ' judge'])
        assert planted == ['the command names ' + FORBIDDEN[0]], 'the isolation scan must see a planted judge name'
        print('SELF-CONTROL isolation rejected: a command line that names the vector judge is refused, and none of the lane commands or sources names it')
        selfs += 1
        assert selfs == EXPECTED_SELF_CONTROLS, 'ran %d self-controls, expected %d' % (selfs, EXPECTED_SELF_CONTROLS)
    print('PASS: float_mutation_lane baseline=pass killed=%d/%d self-controls=%d/%d' % (killed, EXPECTED_MUTANTS, selfs, EXPECTED_SELF_CONTROLS))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', required=True)
    parser.add_argument('--include', required=True)
    parser.add_argument('--generated', required=True)
    parser.add_argument('--suite', required=True)
    parser.add_argument('--core', nargs='+', required=True)
    float_lane(parser.parse_args())
