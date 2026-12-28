"""Bounded host diagnostic launcher; protocol failure cannot qualify guest work."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
helpers = runpy.run_path(str(Path(__file__).with_name('verification.py')))

def run_fixture(runner, payload, expected, budget, identity, timeout=5.0, no_progress_pc=None):
    with tempfile.TemporaryDirectory(prefix='dreamblast-guest-') as temp:
        path = Path(temp) / 'diagnostic.bin'
        path.write_bytes(payload)
        verdict = helpers['evaluate']([str(runner),'--fixture',str(path),'--expect',str(expected),'--budget',str(budget)],expected,budget,identity,timeout,no_progress_pc)
        if path.read_bytes() != payload:
            return {'outcome':'harness-error','detail':'fixture-changed-during-execution'}
        verdict['fixture_sha256'] = hashlib.sha256(payload).hexdigest()
        verdict['fixture_size'] = len(payload)
        return verdict

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--runner', required=True, type=Path)
    parser.add_argument('--fixture', required=True, type=Path)
    parser.add_argument('--identity-file', required=True, type=Path)
    parser.add_argument('--expect', required=True, type=lambda s:int(s,0))
    parser.add_argument('--budget', required=True, type=lambda s:int(s,0))
    parser.add_argument('--timeout', type=float, default=5.0)
    parser.add_argument('--no-progress-pc', type=lambda s:int(s,0))
    args = parser.parse_args()
    try:
        with args.fixture.open('rb') as stream:
            payload = stream.read(257)
        if len(payload)>256:
            verdict={'outcome':'refused','detail':'host-image-bound'}
        else:
            verdict=run_fixture(args.runner,payload,args.expect,args.budget,args.identity_file.read_text().strip(),args.timeout,args.no_progress_pc)
    except OSError as error:
        verdict={'outcome':'harness-error','detail':type(error).__name__}
    print(json.dumps(verdict,sort_keys=True))
    raise SystemExit(0 if verdict['outcome']=='passed' else 1)
