#!/usr/bin/env python3
"""One original continuing C fixture, using qualified Phase 9 primitives."""
import argparse
import importlib.util
import json
import math
from pathlib import Path
import re
import runpy
import sys
import time

ROOT=Path(__file__).resolve().parent.parent
spec=importlib.util.spec_from_file_location('compiled_artifact',ROOT/'tools/compiled_artifact.py')
common=importlib.util.module_from_spec(spec);spec.loader.exec_module(common)
FIXTURE=ROOT/'tests/fixtures/sh4/compiled_interactive.json'
SOURCE=ROOT/'tests/fixtures/sh4/compiled_interactive.c'
LINKER=ROOT/'tests/fixtures/sh4/compiled.ld'
RECIPES=('tools/interactive_guest.py','tools/compiled_artifact.py','tools/compiled_guest.py','tools/sh4-toolchain.json')
SOURCES=('tests/fixtures/sh4/compiled_interactive.c','tests/consumer/interactive.c','tests/fixtures/sh4/compiled.ld')
OBSERVATIONS={'neutral','pressed','released','reset_replay','isolation','refused_load','canaries','mid_iteration'}
CORE_SOURCES=tuple(runpy.run_path(str(ROOT/'tools/verification.py'))['core_source_paths'](ROOT))

def workspace(value):
    p=Path(value);p=p if p.is_absolute() else ROOT/p
    if p.is_symlink() or p.resolve().parent!=ROOT or p.name!='build-phase10':
        raise common.Refusal('invalid_metadata: interactive scratch containment')
    p=p.resolve();marker=p/'.interactive-owner.json'
    if not p.exists():
        p.mkdir();common.write(marker,{'schema':1,'owner':'tools/interactive_guest.py'})
    if common.strict(marker)!={'schema':1,'owner':'tools/interactive_guest.py'}:
        raise common.Refusal('invalid_metadata: interactive ownership')
    return p

def fixture():
    data=common.strict(FIXTURE)
    common.exact_keys(data,('schema','fixture_id','profile','source_sha256','image','oracle','rights','reference','instruction_evidence'))
    if type(data['schema']) is not int or data['schema']!=1 or data['fixture_id']!='dreamblast-original-compiled-interactive-v1' or data['profile']!='dreamcast-direct-load-scene' or data['rights']!=common.RIGHTS:
        raise common.Refusal('invalid_metadata: original interactive identity/rights')
    if data['source_sha256']!={p:common.sha(ROOT/p,1024*1024) for p in SOURCES}:
        raise common.Refusal('identity_mismatch: interactive source')
    image=data['image']
    common.exact_keys(image,('bytes','sha256','load','entry','bss_start','bss_end'))
    if (any(type(image[k]) is not int for k in ('bytes','load','entry','bss_start','bss_end'))
        or image['bytes']!=216 or image['load']!=0x8c010000 or image['entry']!=image['load']
        or image['bss_start']!=0x8c020000 or image['bss_end']!=image['bss_start']
        or not isinstance(image['sha256'],str) or re.fullmatch('[0-9a-f]{64}',image['sha256']) is None):
        raise common.Refusal('invalid_metadata: interactive image bounds')
    if data['oracle']!={'rectangle':[64,64,16,16],'colors':[0x07e0,0xf800,0x07e0],
        'checkpoint':0x8c030000,'sampled':0x8c030004,'busy':0x8c030008,'max_retired_per_transition':16384}:
        raise common.Refusal('invalid_metadata: interactive oracle')
    return data

def build(root,toolchain,timeout=60):
    with common.staged_output(root) as guest: build_stage(root,toolchain,guest,timeout)
    admit(root,toolchain,timeout=timeout)
    print('PASS: original continuing C guest built; bytes=216')

def build_stage(root,toolchain,guest,timeout):
    reviewed=fixture();before=common.tool_id(toolchain,timeout);start=time.perf_counter()
    tools=toolchain/'prefix/bin' 
    common.checked([tools/'sh-elf-gcc',*common.FLAGS,'-nostdlib','-nostartfiles','-nodefaultlibs',
        '-Wl,--no-undefined','-Wl,-T,'+str(LINKER),'-Wl,-Map,'+str(guest/'guest.map'),SOURCE,'-o',guest/'guest.elf'],timeout)
    common.checked([tools/'sh-elf-objcopy','-O','binary',guest/'guest.elf',guest/'guest.bin'],timeout)
    (guest/'guest.dis').write_text(common.checked([tools/'sh-elf-objdump','-d',guest/'guest.elf'],timeout))
    (guest/'guest.sections').write_text(common.checked([tools/'sh-elf-readelf','-SW',guest/'guest.elf'],timeout))
    symbols=common.checked([tools/'sh-elf-nm','-n',guest/'guest.elf'],timeout);(guest/'guest.symbols').write_text(symbols)
    if common.checked([tools/'sh-elf-nm','-u',guest/'guest.elf'],timeout).strip(): raise common.Refusal('invalid_metadata: linked helper')
    actual={m.group(2):int(m.group(1),16) for m in re.finditer(r'^([0-9a-fA-F]+)\s+\w\s+(\S+)\s*$',symbols,re.M)}
    image=reviewed['image'];expected={'_guest_entry':image['entry'],'__image_start':image['load'],
        '__image_end':image['load']+image['bytes'],'__bss_start':image['bss_start'],'__bss_end':image['bss_end']}
    if any(actual.get(k)!=v for k,v in expected.items()): raise common.Refusal('invalid_metadata: link bounds')
    if common.sha(guest/'guest.bin',65536)!=image['sha256']: raise common.Refusal('identity_mismatch: reviewed image')
    if before!=common.tool_id(toolchain,timeout): raise common.Refusal('identity_mismatch: tools changed while building')
    manifest={'schema':1,'fixture_sha256':common.sha(FIXTURE),'sources':reviewed['source_sha256'],
        'recipes':{p:common.sha(ROOT/p) for p in RECIPES},'tools':before,'flags':common.FLAGS,
        'profile':reviewed['profile'],'image':image,'rights':common.RIGHTS,'runtime_objects':[],
        'symbols':expected,'artifacts':{p:common.sha(guest/p) for p in common.FILES},
        'build_seconds':time.perf_counter()-start}
    common.write(guest/'manifest.json',manifest)

def admit(root,toolchain,selected=None,timeout=60):
    reviewed=fixture();path=Path(selected) if selected else root/'guest/manifest.json'
    if path.is_symlink() or path.resolve()!=root/'guest/manifest.json': raise common.Refusal('invalid_metadata: manifest path')
    data=common.strict(path)
    common.exact_keys(data,('schema','fixture_sha256','sources','recipes','tools','flags','profile','image','rights','runtime_objects','symbols','artifacts','build_seconds'))
    if type(data['schema']) is not int or data['schema']!=1 or data['fixture_sha256']!=common.sha(FIXTURE):
        raise common.Refusal('invalid_metadata: interactive manifest schema')
    if type(data['build_seconds']) not in (int,float) or not math.isfinite(data['build_seconds']) or data['build_seconds']<0:
        raise common.Refusal('invalid_metadata: build duration')
    expected={'_guest_entry':0x8c010000,'__image_start':0x8c010000,'__image_end':0x8c010000+reviewed['image']['bytes'],'__bss_start':0x8c020000,'__bss_end':0x8c020000}
    if data['image']!=reviewed['image'] or data['sources']!=reviewed['source_sha256'] or data['symbols']!=expected or any(type(v) is not int for v in data['symbols'].values()):
        raise common.Refusal('identity_mismatch: guest layout/source')
    if data['recipes']!={p:common.sha(ROOT/p) for p in RECIPES} or data['tools']!=common.tool_id(toolchain,timeout) or data['flags']!=common.FLAGS:
        raise common.Refusal('identity_mismatch: interactive recipe/tool')
    if data['profile']!='dreamcast-direct-load-scene' or data['rights']!=common.RIGHTS or data['runtime_objects']!=[]:
        raise common.Refusal('invalid_metadata: profile/rights/runtime')
    if data['artifacts']!={p:common.sha(root/'guest'/p,65536 if p=='guest.bin' else 16*1024*1024) for p in common.FILES} or common.sha(root/'guest/guest.bin',65536)!=reviewed['image']['sha256']:
        raise common.Refusal('identity_mismatch: interactive artifact')
    return data

def validate_report(result,image_bytes,identity):
    if result.returncode!=0 or result.stderr: raise common.Refusal('semantic_mismatch: '+result.stderr)
    try:
        value=json.loads(result.stdout)
        common.exact_keys(value,('schema','status','image_bytes','core_identity','observations','polls','retired'))
        if type(value['schema']) is not int or value['schema']!=1 or value['status']!='passed' or type(value['image_bytes']) is not int or value['image_bytes']!=image_bytes or value['core_identity']!=identity:
            raise ValueError('identity')
        if not isinstance(value['observations'],list) or set(value['observations'])!=OBSERVATIONS or len(value['observations'])!=len(OBSERVATIONS): raise ValueError('observations')
        for name in ('polls','retired'):
            numbers=value[name]
            if not isinstance(numbers,list) or len(numbers)!=3 or any(type(n) is not int or n<=0 for n in numbers) or not numbers[0]<numbers[1]<numbers[2]: raise ValueError('progress')
        if value['polls']!=[1,3,4] or value['retired']!=[1173,3443,4577]: raise ValueError('independent source/work trace')
    except (ValueError,KeyError,TypeError) as error: raise common.Refusal('missing_output: lifecycle protocol') from error
    return value

def verify(root,toolchain,controls=False,identity=None,core_build=None,configuration='Release',timeout=60):
    data=admit(root,toolchain,timeout=timeout)
    if core_build is not None:
        common.checked(['cmake','--build',core_build,'--config',configuration,'--parallel','2'],timeout)
        common.checked([sys.executable,'-I',ROOT/'tests/test_package.py',ROOT,core_build,configuration,'/usr/bin/cc',
            '--compiled-manifest',toolchain/'guest/manifest.json','--interactive-manifest',root/'guest/manifest.json'],timeout)
    cases=[]
    for lane in ('installed','relocated'):
        record=common.strict(root/('consumer-'+lane+'.json'))
        common.exact_keys(record,('executable','core_identity','executable_sha256','core_sources'))
        if record['core_sources']!={p:common.sha(ROOT/p) for p in CORE_SOURCES} or (identity and record['core_identity']!=identity):
            raise common.Refusal('identity_mismatch: current Core')
        executable=Path(record['executable'])
        if not executable.resolve().is_relative_to(toolchain/'consumers') or common.sha(executable,256*1024*1024)!=record['executable_sha256']:
            raise common.Refusal('identity_mismatch: retained interactive consumer')
        args=[executable,root/'guest/guest.bin',str(data['image']['bytes'])]
        result=common.execute(args,timeout)
        value=validate_report(result,data['image']['bytes'],record['core_identity'])
        cases.append({'name':lane,'status':'passed','report':value,'stdout':result.stdout,'stderr':result.stderr,'exit_code':result.returncode})
        if controls:
            for mode,expected,reason in (('wrong-pixel',77,'semantic_mismatch'),('unsupported',75,'unsupported_instruction')):
                result=common.execute([*args,mode],timeout)
                if result.returncode!=expected or not result.stderr.startswith(reason): raise common.Refusal('harness_error: interactive negative reason')
                cases.append({'name':lane+'-'+mode,'status':'expected_failure','exit_code':result.returncode,'stderr':result.stderr})
    report={'schema':1,'status':'passed','manifest_sha256':common.sha(root/'guest/manifest.json'),
        'image_sha256':data['image']['sha256'],'cases':cases}
    common.write(root/('interactive-controls.json' if controls else 'interactive-positive.json'),report)
    print('PASS: continuing C installed/relocated lifecycle'+(' and controls' if controls else ''))

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=('build','admit','verify-positive','verify-controls'))
    p.add_argument('--scratch',default='build-phase10');p.add_argument('--toolchain',default='build-phase9')
    p.add_argument('--timeout',type=int,default=60);p.add_argument('--identity-file',type=Path)
    p.add_argument('--core-build',type=Path);p.add_argument('--configuration',default='Release')
    a=p.parse_args()
    if not 1<=a.timeout<=60:p.error('timeout must be 1..60')
    try:
        root=workspace(a.scratch);tools=common.workspace(a.toolchain)
        if a.action=='build':build(root,tools,a.timeout)
        elif a.action=='admit':admit(root,tools,timeout=a.timeout);print('PASS: interactive admission')
        else:
            core=a.core_build
            if core is None and a.identity_file is None and not (root/'consumer-installed.json').exists():core=ROOT/'build-phase9-core'
            verify(root,tools,a.action=='verify-controls',common.bounded(a.identity_file,256).decode().strip() if a.identity_file else None,core,a.configuration,a.timeout)
    except (common.Refusal,OSError,ValueError,KeyError,TypeError) as error:print(str(error),file=sys.stderr);return 1
    return 0
if __name__=='__main__':raise SystemExit(main())
