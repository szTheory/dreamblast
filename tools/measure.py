"""Correctness-first public API workload and exact-artifact host measurement."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import runpy
import statistics
import subprocess
import sys
import time
root=Path(__file__).resolve().parent.parent
helpers=runpy.run_path(str(root/'tools/verification.py'))
TOTAL=1000000
TEXT_ROOT=root

def validate_benchmark(record,identity,chunk,revision=None):
    if type(record['schema']) is not int or record['schema']!=1 or record['build_identity']!=identity or type(record['api_revision']) is not int or record['api_revision']!=(helpers['API_REVISION'] if revision is None else revision):
        raise ValueError('wrong benchmark identity/schema/API')
    if record['profile']!='dreamcast-direct-load-diagnostic' or record['work_unit']!='retired-instruction' or record['fixture_hex']!='feaf0900':
        raise ValueError('wrong benchmark profile/work/fixture')
    expected={'total_work':TOTAL,'chunk':chunk,'calls':(TOTAL+chunk-1)//chunk,'retired':TOTAL,
              'pc':0x8c010000,'pending_branch':0,'branch_target':0,'mailbox':0}
    for key,value in expected.items():
        if type(record[key]) is not int or record[key]!=value: raise ValueError('wrong benchmark '+key)
    registers=[0]*16;registers[0]=0x8c010014;registers[15]=0x8c0100fc
    if record['gpr']!=registers or any(type(value) is not int for value in record['gpr']) or record['ram_unchanged'] is not True:
        raise ValueError('wrong benchmark machine state')

def capture_worker(executable,chunk):
    start=time.perf_counter_ns()
    result=subprocess.run([str(executable),'--chunk',str(chunk)],capture_output=True,text=True,timeout=15)
    elapsed=(time.perf_counter_ns()-start)/1e9
    if result.returncode!=0 or result.stderr: raise RuntimeError('benchmark process failed: '+result.stderr)
    benchmark=json.loads(result.stdout,object_pairs_hook=helpers['_pairs'],parse_constant=helpers['_bad_constant'])
    memory={'available':False,'bytes':None,'reason':'platform resident memory unavailable'}
    try:
        import resource
        raw=resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
        # Fresh worker has exactly one child: the native benchmark process.
        if raw>0 and sys.platform in ('darwin','linux'):
            memory={'available':True,'bytes':int(raw)*(1 if sys.platform=='darwin' else 1024),'source':'getrusage(RUSAGE_CHILDREN).ru_maxrss','native_unit':'bytes' if sys.platform=='darwin' else 'KiB'}
    except ImportError:
        pass
    return {'process_seconds':elapsed,'peak_rss':memory,'benchmark':benchmark}

def validate_sample(sample,identity,chunk,revision=None):
    validate_benchmark(sample['benchmark'],identity,chunk,revision)
    elapsed=sample['process_seconds']
    if type(elapsed) not in (int,float) or not math.isfinite(elapsed) or elapsed<=0: raise ValueError('invalid host duration')
    memory=sample['peak_rss']
    if memory['available'] is True:
        if type(memory['bytes']) is not int or memory['bytes']<=0: raise ValueError('invalid resident memory')
    elif memory['available'] is not False or memory['bytes'] is not None or type(memory['reason']) is not str or not memory['reason']:
        raise ValueError('missing resident memory availability')

def one_sample(executable,identity,chunk):
    result=subprocess.run([sys.executable,'-I',str(Path(__file__).resolve()),'--worker','--executable',str(executable),'--chunk',str(chunk)],capture_output=True,text=True,timeout=20)
    if result.returncode!=0 or result.stderr: raise RuntimeError('measurement worker failed: '+result.stderr)
    sample=json.loads(result.stdout)
    validate_sample(sample,identity,chunk)
    return sample

def verification_source_hashes(source_root):
    paths=helpers['verification_source_paths'](source_root)
    return {'verification_source:'+path.relative_to(source_root).as_posix():hashlib.sha256(path.read_bytes()).hexdigest() for path in paths}

def artifact_hashes(metadata):
    paths={'benchmark':Path(metadata['benchmark']),'runner':Path(metadata['runner']),'archive':Path(metadata['archive']),
           'elf_archive':Path(metadata['elf_archive']),
           'benchmark_source':root/'tools/dreamblast-benchmark.c','measurement_source':Path(__file__).resolve()}
    return {**{name:hashlib.sha256(path.read_bytes()).hexdigest() for name,path in paths.items()},**verification_source_hashes(root)}

def validate_check(check,identity,artifacts):
    helpers['require_public_text'](TEXT_ROOT)
    if check['outcome']!='passed' or check['build_identity']!=identity or check['artifacts']!=artifacts:
        raise ValueError('current exact artifacts and verification sources lack a passing canonical check')

def measure(build,config,output,samples):
    if not 1<=samples<=10: raise ValueError('sample count must be1..10')
    metadata=json.loads((build/('targets-'+config+'.json')).read_text())
    identity=(build/('identity-'+config+'.txt')).read_text().strip()
    check=json.loads((build/'evidence/check.json').read_text())
    before=artifact_hashes(metadata)
    validate_check(check,identity,before)
    groups=[]
    for chunk in (TOTAL,1000):
        raw=[one_sample(metadata['benchmark'],identity,chunk) for _ in range(samples)]
        elapsed=statistics.median(sample['process_seconds'] for sample in raw)
        calls=(TOTAL+chunk-1)//chunk
        groups.append({'chunk':chunk,'calls':calls,'total_work':TOTAL,'median_process_seconds':elapsed,
                       'retired_instructions_per_host_second':TOTAL/elapsed,
                       'process_seconds_per_public_call':elapsed/calls,'samples':raw})
    after=artifact_hashes(metadata)
    if before!=after: raise ValueError('artifact changed during measurement')
    overhead=(groups[1]['median_process_seconds']-groups[0]['median_process_seconds'])/(groups[1]['calls']-groups[0]['calls'])
    report={'schema':1,'build_identity':identity,'api_revision':helpers['API_REVISION'],'configuration':config,
            'compiler':metadata['compiler'],'compiler_version':metadata['compiler_version'],
            'platform':platform.system(),'architecture':platform.machine(),'sanitizers':metadata['sanitizers'],
            'profile':'dreamcast-direct-load-diagnostic','work_unit':'retired-instruction','fixture_sha256':hashlib.sha256(bytes.fromhex('feaf0900')).hexdigest(),
            'artifacts_sha256':before,'recipe':'python3 -I tools/measure.py --build-dir build --config Release --output build/measurement.json',
            'batch_groups':groups,'batch_overhead_seconds_per_extra_call_estimate':overhead,
            'timing_limits':'Native subprocess elapsed includes startup/teardown; batch difference includes scheduling/process noise and is not pure API latency or guest cycles.',
            'check_stages':check['stages'],'check_total_seconds':check['total_seconds'],'check_test_seconds':check['test_seconds']}
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS: exact-artifact fixed-work measurements written; process overhead and diagnostic limits explicit')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--worker',action='store_true');parser.add_argument('--executable',type=Path)
    parser.add_argument('--chunk',type=int);parser.add_argument('--build-dir',type=Path,default=root/'build')
    parser.add_argument('--config',default='Release');parser.add_argument('--output',type=Path,default=root/'build/measurement.json')
    parser.add_argument('--samples',type=int,default=3)
    args=parser.parse_args()
    try:
        if args.worker:
            if args.executable is None or args.chunk is None: raise ValueError('worker arguments missing')
            print(json.dumps(capture_worker(args.executable,args.chunk)))
        else: measure(args.build_dir.resolve(),args.config,args.output.resolve(),args.samples)
    except (OSError,ValueError,KeyError,TypeError,RuntimeError,subprocess.TimeoutExpired) as error:
        print('Measurement refused: '+str(error),file=sys.stderr);raise SystemExit(1)
