#!/usr/bin/env python3
"""One original timer-paced C fixture, using qualified Phase 9 primitives."""
import argparse
import importlib.util
import json
import math
import os
from pathlib import Path
import re
import runpy
import sys
import tempfile
import time

ROOT=Path(__file__).resolve().parent.parent
spec=importlib.util.spec_from_file_location('compiled_artifact',ROOT/'tools/compiled_artifact.py')
common=importlib.util.module_from_spec(spec);spec.loader.exec_module(common)
FIXTURE=ROOT/'tests/fixtures/sh4/compiled_paced.json'
LITERALS=ROOT/'tests/fixtures/sh4/paced_literals.json'
SOURCE=ROOT/'tests/fixtures/sh4/compiled_paced.c'
LINKER=ROOT/'tests/fixtures/sh4/compiled_paced.ld'
RECIPES=('tools/paced_guest.py','tools/compiled_artifact.py','tools/compiled_guest.py','tools/sh4-toolchain.json')
SOURCES=('tests/fixtures/sh4/compiled_paced.c','tests/fixtures/sh4/compiled_paced.ld','tests/consumer/paced.c')
OBSERVATIONS=['first_tick','released','pressed','mid_period','wrap','only_in_handler','reset_replay','isolation','refused_load','canaries']
TRACE_LABEL='measured on this Core; a regression record, not an oracle'
CONTROLS=(('wrong-pixel',77,'semantic_mismatch'),('unsupported',75,'unsupported_instruction'),('no-tick',74,'missing_output'))
NO_TICK_PREFIX='missing_output: no completed tick'
NO_TICK_WORD=0x400000F0
PERIOD=4112
WINDOW=16384
CORE_SOURCES=tuple(runpy.run_path(str(ROOT/'tools/verification.py'))['core_source_paths'](ROOT))
LOAD=0x8c010000
TRAMPOLINE=[0xD001,0x402B,0x0009,0x0009]
STATUS_WORD=0x40000000
ORACLE={'row_y':64,'x0':64,'tile':16,'tiles':16,'released':0x07e0,'pressed':0xf800,
    'tick':0x8c030000,'sampled':0x8c030004,'busy':0x8c030008,
    'tcor0':0x100,'divisor':16,'period':4112,'max_retired_per_tick':16384}
FORBIDDEN=re.compile(r'\b(jsr|bsr|bsrf)\b|\bsts\.l\s+pr\b')

def workspace(value):
    p=Path(value);p=p if p.is_absolute() else ROOT/p
    if p.is_symlink() or p.resolve().parent!=ROOT or p.name!='build-phase14':
        raise common.Refusal('invalid_metadata: paced scratch containment')
    p=p.resolve();marker=p/'.paced-owner.json'
    if not p.exists():
        p.mkdir();common.write(marker,{'schema':1,'owner':'tools/paced_guest.py'})
    if common.strict(marker)!={'schema':1,'owner':'tools/paced_guest.py'}:
        raise common.Refusal('invalid_metadata: paced ownership')
    return p

def fixture():
    data=common.strict(FIXTURE)
    common.exact_keys(data,('schema','fixture_id','profile','source_sha256','image','oracle','trampoline','rights','reference','instruction_evidence','measured_trace'))
    if type(data['schema']) is not int or data['schema']!=1 or data['fixture_id']!='dreamblast-original-compiled-paced-v1' or data['profile']!='dreamcast-direct-load-scene' or data['rights']!=common.RIGHTS:
        raise common.Refusal('invalid_metadata: original paced identity/rights')
    if data['source_sha256']!={p:common.sha(ROOT/p,1024*1024) for p in SOURCES}:
        raise common.Refusal('identity_mismatch: paced source')
    image=data['image']
    common.exact_keys(image,('bytes','sha256','load','entry','bss_start','bss_end','vector','handler','sr_word'))
    if (any(type(image[k]) is not int for k in ('bytes','load','entry','bss_start','bss_end','vector','handler','sr_word'))
        or image['bytes']&1 or not 0x610<=image['bytes']<=65536 or image['load']!=LOAD or image['entry']!=image['load']
        or image['bss_start']!=0x8c020000 or image['bss_end']!=image['bss_start'] or image['vector']!=LOAD+0x600
        or not LOAD<=image['handler']<LOAD+0x600 or not LOAD<=image['sr_word']<LOAD+0x600 or image['handler']&1 or image['sr_word']&3
        or not isinstance(image['sha256'],str) or re.fullmatch('[0-9a-f]{64}',image['sha256']) is None):
        raise common.Refusal('invalid_metadata: paced image bounds')
    if data['oracle']!=ORACLE or data['trampoline']!=TRAMPOLINE:
        raise common.Refusal('invalid_metadata: paced oracle')
    if data['reference']!='R01UH0456EJ0702' or data['instruction_evidence']!=['and-imm-r0','shld']:
        raise common.Refusal('invalid_metadata: paced reference')
    trace=data['measured_trace']
    common.exact_keys(trace,('label','ticks','retired','handler_max'))
    if (trace['label']!=TRACE_LABEL or trace['ticks']!=sorted(set(trace['ticks'])) or len(trace['ticks'])!=5
        or any(type(n) is not int or n<=0 for n in trace['ticks']+trace['retired']) or len(trace['retired'])!=5
        or trace['retired']!=sorted(set(trace['retired'])) or type(trace['handler_max']) is not int or trace['handler_max']<=0):
        raise common.Refusal('invalid_metadata: paced measured trace')
    probe=common.strict(LITERALS)['probe']
    if probe['image_sha256']!=image['sha256'] or probe['image_bytes']!=image['bytes'] or probe['source_sha256']!=common.sha(SOURCE,1024*1024):
        raise common.Refusal('identity_mismatch: image is not the probed final image')
    return data

def le_word(data,offset):
    return data[offset]|data[offset+1]<<8

def check_image(data,dis,reviewed):
    """Words and instructions of the retained image, from the bytes and the disassembly alone."""
    image=reviewed['image'];start=image['load']
    if len(data)!=image['bytes'] or [le_word(data,0x600+2*i) for i in range(4)]!=TRAMPOLINE:
        raise common.Refusal('invalid_metadata: vector trampoline words')
    if int.from_bytes(data[0x608:0x60c],'little')!=image['handler']:
        raise common.Refusal('invalid_metadata: vector handler literal')
    offset=image['sr_word']-start
    if int.from_bytes(data[offset:offset+4],'little')!=STATUS_WORD:
        raise common.Refusal('invalid_metadata: status register word')
    lines=dis.splitlines();labels=[i for i,line in enumerate(lines) if re.fullmatch(r'[0-9a-f]+ <_paced_handler>:',line)]
    if len(labels)!=1: raise common.Refusal('invalid_metadata: handler listing')
    body=[]
    for line in lines[labels[0]+1:]:
        body.append(line)
        if re.search(r'\trte\s*$',line): break
    slot=lines[labels[0]+1+len(body)] if labels[0]+1+len(body)<len(lines) else ''
    if not body or not re.search(r'\trte\s*$',body[-1]) or not re.search(r'\tnop\s*$',slot) or FORBIDDEN.search('\n'.join(body+[slot])):
        raise common.Refusal('invalid_metadata: handler is not a leaf ending in rte then nop')
    for word in reachable_words(data,start,(image['entry'],image['handler'],image['vector'])):
        if word in (0x001B,) or (word&0xF0FF)==0x400B or (word&0xF0FF)==0x4022 or (word&0xF0FF)==0x0003 or (word&0xF000)==0xB000:
            raise common.Refusal('invalid_metadata: call, link-register save or sleep reachable')

def reachable_words(data,start,roots):
    """Instruction words reachable from the roots by following branches; literal pools are not visited."""
    seen=set();found=[];stack=list(roots)
    while stack:
        pc=stack.pop()
        while pc not in seen:
            op=le_word(data,pc-start);seen.add(pc);found.append(op);hi=op&0xF000
            if hi==0xA000 or (op&0xFF00) in (0x8D00,0x8F00):
                slot=pc+2;found.append(le_word(data,slot-start));seen.add(slot)
                offset=(op&0x0FFF)-(0x1000 if op&0x0800 else 0) if hi==0xA000 else (op&0xFF)-(0x100 if op&0x80 else 0)
                stack.append(pc+4+2*offset)
                if hi==0xA000: break
                pc+=4;continue
            if (op&0xFF00) in (0x8900,0x8B00):
                stack.append(pc+4+2*((op&0xFF)-(0x100 if op&0x80 else 0)))
            elif op in (0x000B,0x002B) or (op&0xF0FF)==0x402B:
                slot=pc+2;found.append(le_word(data,slot-start));seen.add(slot);break
            pc+=2
    return found

def build(root,toolchain,timeout=60):
    with common.staged_output(root) as guest: build_stage(root,toolchain,guest,timeout)
    admit(root,toolchain,timeout=timeout)
    print('PASS: original timer-paced C guest built; bytes='+str(fixture()['image']['bytes']))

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
    if any(actual.get(k)!=v for k,v in expected_symbols(reviewed).items()): raise common.Refusal('invalid_metadata: link bounds')
    if common.sha(guest/'guest.bin',65536)!=reviewed['image']['sha256']: raise common.Refusal('identity_mismatch: reviewed image')
    check_image(common.bounded(guest/'guest.bin',65536),(guest/'guest.dis').read_text(),reviewed)
    if before!=common.tool_id(toolchain,timeout): raise common.Refusal('identity_mismatch: tools changed while building')
    manifest={'schema':1,'fixture_sha256':common.sha(FIXTURE),'sources':reviewed['source_sha256'],
        'recipes':{p:common.sha(ROOT/p) for p in RECIPES},'tools':before,'flags':common.FLAGS,
        'profile':reviewed['profile'],'image':reviewed['image'],'rights':common.RIGHTS,'runtime_objects':[],
        'symbols':expected_symbols(reviewed),'artifacts':{p:common.sha(guest/p) for p in common.FILES},
        'build_seconds':time.perf_counter()-start}
    common.write(guest/'manifest.json',manifest)

def expected_symbols(reviewed):
    image=reviewed['image']
    return {'_guest_entry':image['entry'],'__image_start':image['load'],'__image_end':image['load']+image['bytes'],
        '__bss_start':image['bss_start'],'__bss_end':image['bss_end'],'_paced_vector':image['vector'],
        '_paced_handler':image['handler'],'_paced_sr_word':image['sr_word']}

def admit(root,toolchain,selected=None,timeout=60):
    reviewed=fixture();path=Path(selected) if selected else root/'guest/manifest.json'
    if path.is_symlink() or path.resolve()!=root/'guest/manifest.json': raise common.Refusal('invalid_metadata: manifest path')
    data=common.strict(path)
    common.exact_keys(data,('schema','fixture_sha256','sources','recipes','tools','flags','profile','image','rights','runtime_objects','symbols','artifacts','build_seconds'))
    if type(data['schema']) is not int or data['schema']!=1 or data['fixture_sha256']!=common.sha(FIXTURE):
        raise common.Refusal('invalid_metadata: paced manifest schema')
    if type(data['build_seconds']) not in (int,float) or not math.isfinite(data['build_seconds']) or data['build_seconds']<0:
        raise common.Refusal('invalid_metadata: build duration')
    expected=expected_symbols(reviewed)
    if data['image']!=reviewed['image'] or data['sources']!=reviewed['source_sha256'] or data['symbols']!=expected or any(type(v) is not int for v in data['symbols'].values()):
        raise common.Refusal('identity_mismatch: guest layout/source')
    if data['recipes']!={p:common.sha(ROOT/p) for p in RECIPES} or data['tools']!=common.tool_id(toolchain,timeout) or data['flags']!=common.FLAGS:
        raise common.Refusal('identity_mismatch: paced recipe/tool')
    if data['profile']!='dreamcast-direct-load-scene' or data['rights']!=common.RIGHTS or data['runtime_objects']!=[]:
        raise common.Refusal('invalid_metadata: profile/rights/runtime')
    if data['artifacts']!={p:common.sha(root/'guest'/p,65536 if p=='guest.bin' else 16*1024*1024) for p in common.FILES} or common.sha(root/'guest/guest.bin',65536)!=reviewed['image']['sha256']:
        raise common.Refusal('identity_mismatch: paced artifact')
    check_image(common.bounded(root/'guest/guest.bin',65536),(root/'guest/guest.dis').read_text(),reviewed)
    return data

def validate_report(result,image_bytes,identity):
    if result.returncode!=0 or result.stderr: raise common.Refusal('semantic_mismatch: '+result.stderr)
    try:
        value=json.loads(result.stdout)
        common.exact_keys(value,('schema','status','image_bytes','core_identity','observations','ticks','retired','handler_max'))
        if type(value['schema']) is not int or value['schema']!=1 or value['status']!='passed' or type(value['image_bytes']) is not int or value['image_bytes']!=image_bytes or value['core_identity']!=identity:
            raise ValueError('identity')
        if value['observations']!=OBSERVATIONS: raise ValueError('observations')
        for name in ('ticks','retired'):
            numbers=value[name]
            if not isinstance(numbers,list) or len(numbers)!=5 or any(type(n) is not int or n<=0 for n in numbers) or numbers!=sorted(set(numbers)): raise ValueError('progress')
        handler=value['handler_max']
        if type(handler) is not int or handler<=0 or 2*handler>PERIOD or PERIOD+handler>=WINDOW: raise ValueError('handler bound')
        trace=fixture()['measured_trace']
        if value['ticks']!=trace['ticks'] or value['retired']!=trace['retired'] or handler!=trace['handler_max']: raise ValueError('measured work trace')
    except (ValueError,KeyError,TypeError) as error: raise common.Refusal('missing_output: paced protocol') from error
    return value

def no_tick_image(root,data):
    """A copy of the admitted image whose status word masks every interrupt; the admitted image is never modified."""
    image=bytearray(common.bounded(root/'guest/guest.bin',65536));offset=data['image']['sr_word']-data['image']['load']
    if int.from_bytes(image[offset:offset+4],'little')!=STATUS_WORD: raise common.Refusal('invalid_metadata: status register word')
    image[offset:offset+4]=NO_TICK_WORD.to_bytes(4,'little')
    directory=root/'controls'
    if directory.is_symlink(): raise common.Refusal('invalid_metadata: controls directory link')
    directory.mkdir(exist_ok=True)
    path=common.output_path(directory/'no-tick.bin')
    descriptor,temporary=tempfile.mkstemp(prefix='.control-',dir=directory)
    try:
        with os.fdopen(descriptor,'wb') as stream: stream.write(bytes(image))
        os.replace(temporary,path)
    finally: Path(temporary).unlink(missing_ok=True)
    return path

def verify(root,toolchain,controls=False,identity=None,core_build=None,configuration='Release',timeout=60):
    data=admit(root,toolchain,timeout=timeout)
    if core_build is not None:
        common.checked(['cmake','--build',core_build,'--config',configuration,'--parallel','2'],timeout)
        common.checked([sys.executable,'-I',ROOT/'tests/test_package.py',ROOT,core_build,configuration,'/usr/bin/cc',
            '--compiled-manifest',toolchain/'guest/manifest.json','--interactive-manifest',ROOT/'build-phase10/guest/manifest.json',
            '--paced-manifest',root/'guest/manifest.json'],timeout)
    cases=[];refused=0
    stalled=no_tick_image(root,data) if controls else None
    for lane in ('installed','relocated'):
        record=common.strict(root/('consumer-'+lane+'.json'))
        common.exact_keys(record,('executable','core_identity','executable_sha256','core_sources'))
        if record['core_sources']!={p:common.sha(ROOT/p) for p in CORE_SOURCES} or (identity and record['core_identity']!=identity):
            raise common.Refusal('identity_mismatch: current Core')
        executable=Path(record['executable'])
        if not executable.resolve().is_relative_to(toolchain/'consumers') or common.sha(executable,256*1024*1024)!=record['executable_sha256']:
            raise common.Refusal('identity_mismatch: retained paced consumer')
        args=[executable,root/'guest/guest.bin',str(data['image']['bytes'])]
        result=common.execute(args,timeout)
        value=validate_report(result,data['image']['bytes'],record['core_identity'])
        cases.append({'name':lane,'status':'passed','report':value,'core_identity':record['core_identity'],'stdout':result.stdout,'stderr':result.stderr,'exit_code':result.returncode})
        if controls:
            for mode,expected,reason in CONTROLS:
                chosen=[executable,stalled,str(data['image']['bytes'])] if mode=='no-tick' else [*args,mode]
                result=common.execute(chosen,timeout)
                if result.returncode!=expected or not result.stderr.startswith(NO_TICK_PREFIX if mode=='no-tick' else reason): raise common.Refusal('harness_error: paced negative reason')
                cases.append({'name':lane+'-'+mode,'status':'expected_failure','exit_code':result.returncode,'stderr':result.stderr})
                print('CONTROL paced '+lane+'-'+mode+' reason='+reason+' exit='+str(result.returncode));refused+=1
    report={'schema':1,'status':'passed','manifest_sha256':common.sha(root/'guest/manifest.json'),
        'image_sha256':data['image']['sha256'],'cases':cases}
    common.write(root/('paced-controls.json' if controls else 'paced-positive.json'),report)
    print('PASS: paced_guest_contract installed relocated controls='+str(refused)+'/6' if controls else 'PASS: timer-paced C installed/relocated journey')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=('build','admit','verify-positive','verify-controls'))
    p.add_argument('--scratch',default='build-phase14');p.add_argument('--toolchain',default='build-phase9')
    p.add_argument('--timeout',type=int,default=60);p.add_argument('--identity-file',type=Path)
    p.add_argument('--core-build',type=Path);p.add_argument('--configuration',default='Release')
    a=p.parse_args()
    if not 1<=a.timeout<=60:p.error('timeout must be 1..60')
    try:
        root=workspace(a.scratch);tools=common.workspace(a.toolchain)
        if a.action=='build':build(root,tools,a.timeout)
        elif a.action=='admit':admit(root,tools,timeout=a.timeout);print('PASS: paced admission')
        else:
            verify(root,tools,a.action=='verify-controls',common.bounded(a.identity_file,256).decode().strip() if a.identity_file else None,a.core_build,a.configuration,a.timeout)
    except (common.Refusal,OSError,ValueError,KeyError,TypeError) as error:print(str(error),file=sys.stderr);return 1
    return 0
if __name__=='__main__':raise SystemExit(main())
