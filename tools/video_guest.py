#!/usr/bin/env python3
"""One original level-6 frame-count C fixture for the video profile, using qualified primitives."""
import argparse
import importlib.util
import json
import math
from pathlib import Path
import re
import hashlib
import os
import runpy
import sys
import tempfile
import time

ROOT=Path(__file__).resolve().parent.parent
spec=importlib.util.spec_from_file_location('compiled_artifact',ROOT/'tools/compiled_artifact.py')
common=importlib.util.module_from_spec(spec);spec.loader.exec_module(common)
FIXTURE=ROOT/'tests/fixtures/sh4/compiled_video.json'
SOURCE=ROOT/'tests/fixtures/sh4/compiled_video.c'
LINKER=ROOT/'tests/fixtures/sh4/compiled_video.ld'
LITERALS=ROOT/'tests/fixtures/sh4/video_literals.json'
TIMER_LITERALS=ROOT/'tests/fixtures/sh4/timer_literals.json'
RECIPES=('tools/video_guest.py','tools/compiled_artifact.py','tools/compiled_guest.py','tools/sh4-toolchain.json')
SOURCES=('tests/fixtures/sh4/compiled_video.c','tests/fixtures/sh4/compiled_video.ld','tests/consumer/video.c')
OBSERVATIONS=['frame_count','event_code','timer_marker','pixels','frame_written','timer_exact','band']
NO_TICK_WORD=0x400000F0
CONTROLS=(('wrong-value',81,'semantic_mismatch'),('unsupported-profile',82,'guest_failure'),('no-tick',83,'missing_output'),('wrong-band',84,'band_mismatch'),('wrong-divisor',85,'timer_mismatch'))
WRONG_DIVISOR=4 # the TPSC 1 divisor in place of the admitted TPSC 0 value: the exact counter relation must refuse it
PROFILE_STOP='stop=DB_STOP_STORE_FAULT'
PROFILE_FAULT=0xA05F6930 # the level-6 mask register: the first store of the entry the scene profile refuses; the four display stores before it are accepted
CORE_SOURCES=tuple(runpy.run_path(str(ROOT/'tools/verification.py'))['core_source_paths'](ROOT))
LOAD=0x8c010000
TRAMPOLINE=[0xD001,0x402B,0x0009,0x0009]
STATUS_WORD=0x40000000
FRAMES=3
FRAME_BYTES=153600
SCRATCH='build-phase23'
OWNER={'schema':1,'owner':'tools/video_guest.py'}
ORACLE={'count':0x8c030000,'marker':0x8c030004,'slot_ptr':0x8c030008,'slots':0x8c030010,'slot_span':0x7f,'bar_y':104,'bar_x':32,'tile_w':32,'tile_h':32,
    'tiles':8,'green':0x07e0,'red':0xf800,'frames':FRAMES,'intevt':0x320}
DISTANCE_KEYS=('tstr_store_index','tstr_to_marker','vector_to_handler','handler_to_tcnt_load','tcnt_load_to_store')
# The straight-line store log of the entry function, in program order: width in bytes, address, value. The two special registers
# follow: the vector base and the status register word read from the image.
ENTRY_STORES=[[4,0xa05f8044,0x00800005],[4,0xa05f8048,9],[4,0xa05f8050,0],[4,0xa05f805c,0x0013bc9f],[4,0x8c030000,0],[4,0x8c030004,0],[4,0x8c030008,0x8c030010],
    [4,0xa05f6930,8],[4,0xa05f6900,0x18],[4,0xa05f80cc,0x00150104],[4,0xa05f80d8,0x020c0359],[4,0xffd80008,0xffffffff],
    [4,0xffd8000c,0xffffffff],[2,0xffd80010,0],[1,0xffd80004,1],[4,0x8c030004,1]]
# The instruction forms the video profile decodes and this image may use, as (mask, match) pairs from the SH-4 manual encodings:
# no compare, subtract, negate, delayed true-branch, single-bit shift, indexed or displacement load, multiply or divide.
SUPPORTED=((0xF000,0xE000),(0xF000,0x7000),(0xF00F,0x6003),(0xF00F,0x300C),(0xF00F,0x2008),(0xFF00,0xC800),(0xFF00,0xC900),
    (0xF00F,0x400D),(0xF00F,0x2000),(0xF00F,0x2001),(0xF00F,0x2002),(0xF000,0x1000),(0xF00F,0x2006),(0xF00F,0x6000),(0xF00F,0x6001),
    (0xF00F,0x6002),(0xF00F,0x600C),(0xF00F,0x600D),(0xF000,0x9000),(0xF000,0xD000),(0xF0FF,0x4010),(0xFF00,0x8B00),(0xFF00,0x8900),
    (0xF000,0xA000),(0xF0FF,0x402B),(0xFF00,0x8F00),(0xFFFF,0x0009),(0xF0FF,0x400E),(0xF0FF,0x402E),(0xFFFF,0x002B))
TCNT0=0xffd8000c
INTEVT=0xff000028
FORBIDDEN_TEXT=re.compile(r'\b(mul[a-z.]*|dmul[a-z.]*|div0[su]?|div1|mac\.[lw]|jsr|bsr|bsrf|sleep|trapa)\b|\bsts\.l\s+pr\b|\br(8|9|1[0-5])\b')
INSTRUCTION=re.compile(r'^\s*([0-9a-f]+):\t([0-9a-f]{2}) ([0-9a-f]{2})\s*\t(.*)$')

def workspace(value):
    p=Path(value);p=p if p.is_absolute() else ROOT/p
    if p.is_symlink() or p.resolve().parent!=ROOT or p.name!=SCRATCH:
        raise common.Refusal('invalid_metadata: video scratch containment')
    p=p.resolve();marker=p/'.video-owner.json'
    if not p.exists():
        p.mkdir();common.write(marker,OWNER)
    if common.strict(marker)!=OWNER:
        raise common.Refusal('invalid_metadata: video ownership')
    return p

def fixture():
    data=common.strict(FIXTURE)
    common.exact_keys(data,('schema','fixture_id','profile','source_sha256','image','oracle','trampoline','distances','timing','frame_sha256','entry_stores','rights','reference'))
    if type(data['schema']) is not int or data['schema']!=1 or data['fixture_id']!='dreamblast-original-compiled-video-v1' or data['profile']!='dreamcast-direct-load-video' or data['rights']!=common.RIGHTS:
        raise common.Refusal('invalid_metadata: original video identity/rights')
    if data['source_sha256']!={p:common.sha(ROOT/p,1024*1024) for p in SOURCES}:
        raise common.Refusal('identity_mismatch: video source')
    image=data['image']
    common.exact_keys(image,('bytes','sha256','load','entry','bss_start','bss_end','vector','handler','sr_word'))
    if (any(type(image[k]) is not int for k in ('bytes','load','entry','bss_start','bss_end','vector','handler','sr_word'))
        or image['bytes']&1 or not 0x610<=image['bytes']<=65536 or image['load']!=LOAD or image['entry']!=image['load']
        or image['bss_start']!=0x8c020000 or image['bss_end']!=image['bss_start'] or image['vector']!=LOAD+0x600
        or not LOAD<=image['handler']<LOAD+0x600 or not LOAD<=image['sr_word']<LOAD+0x600 or image['handler']&1 or image['sr_word']&3
        or not isinstance(image['sha256'],str) or re.fullmatch('[0-9a-f]{64}',image['sha256']) is None):
        raise common.Refusal('invalid_metadata: video image bounds')
    if data['oracle']!=ORACLE or data['trampoline']!=TRAMPOLINE or data['entry_stores']!=ENTRY_STORES:
        raise common.Refusal('invalid_metadata: video oracle')
    common.exact_keys(data['distances'],DISTANCE_KEYS)
    if any(type(data['distances'][k]) is not int or data['distances'][k]<1 for k in DISTANCE_KEYS):
        raise common.Refusal('invalid_metadata: video distances')
    if data['reference']!='R01UH0456EJ0702':
        raise common.Refusal('invalid_metadata: video reference')
    if data['timing']!=timing():
        raise common.Refusal('identity_mismatch: video timing fields differ from the literal file')
    if data['frame_sha256']!=hashlib.sha256(frame_model(data['oracle'],FRAMES)).hexdigest():
        raise common.Refusal('identity_mismatch: video frame digest differs from the independent model')
    return data

def timing():
    """The divisor and the retired-instruction window around the model frame length, from the literal file; the divisor must be the timer literal's TPSC 0 value."""
    data=common.strict(LITERALS)
    common.exact_keys(data,('schema','fixture_id','label','claim','rows'))
    if data['schema']!=1 or data['fixture_id']!='dreamblast-video-literals-v1' or data['label']!='community-nominal, not measured':
        raise common.Refusal('invalid_metadata: video literals identity')
    rows={r['id']:r for r in data['rows']}
    divisor=rows['timer-divisor-tpsc0'];band=rows['tmu-band-retired-per-frame']
    if divisor['tag']!='declared-simplification' or band['tag']!='declared-simplification' or band['label']!='community-nominal, not measured':
        raise common.Refusal('invalid_metadata: video literal tags')
    timer=[l for l in common.strict(TIMER_LITERALS)['literals'] if l['id']=='div-4-16-64'][0]['value']['tpsc0']
    derivation=band['derivation']
    common.exact_keys(derivation,('pixel_clocks_per_frame','iclk_per_pixel_clock','model_frame_retired','tolerance_percent','model_frame_retired_rule','low','high'))
    pixels,(iclk,pixel),nominal,percent=derivation['pixel_clocks_per_frame'],derivation['iclk_per_pixel_clock'],derivation['model_frame_retired'],derivation['tolerance_percent']
    if (any(type(v) is not int for v in (pixels,iclk,pixel,nominal,percent)) or pixels!=858*525 or nominal!=-(-pixels*iclk//pixel) or not 0<percent<100
        or type(divisor['value']) is not int or divisor['value']!=timer
        or band['low']!=nominal*(100-percent)//100 or band['high']!=-(-nominal*(100+percent)//100)):
        raise common.Refusal('invalid_metadata: video literal arithmetic')
    return {'divisor':divisor['value'],'band_low':band['low'],'band_high':band['high']}

def frame_model(oracle,count):
    """The 320 x 240 RGB565 little-endian frame of the bar for a frame count, from the tile constants alone; zero outside the bar."""
    rows=bytearray()
    for y in range(240):
        for x in range(320):
            inside=oracle['bar_y']<=y<oracle['bar_y']+oracle['tile_h'] and oracle['bar_x']<=x<oracle['bar_x']+oracle['tiles']*oracle['tile_w']
            value=(oracle['green'] if (count>>((x-oracle['bar_x'])//oracle['tile_w']))&1 else oracle['red']) if inside else 0
            rows+=value.to_bytes(2,'little')
    return bytes(rows)

def consumer_args(data,band=None,mode=None,divisor=None):
    """The distances, divisor and band the consumer takes after the frame path; the control modes change only the band or the divisor, or add a mode word."""
    d=data['distances'];t=data['timing'];low,high=band or (t['band_low'],t['band_high'])
    return [str(d['tstr_store_index']),str(d['tstr_to_marker']),str(d['tcnt_load_to_store']),str(divisor or t['divisor']),str(low),str(high)]+([mode] if mode else [])

def le_word(data,offset):
    return data[offset]|data[offset+1]<<8

def listing(dis):
    """Address to (word, text) of every instruction line of a disassembly."""
    rows={}
    for line in dis.splitlines():
        found=INSTRUCTION.match(line)
        if found: rows[int(found.group(1),16)]=(int(found.group(2),16)|int(found.group(3),16)<<8,found.group(4))
    return rows

def is_branch(op):
    return ((op&0xF000) in (0xA000,0xB000) or (op&0xFF00) in (0x8900,0x8B00,0x8D00,0x8F00,0xC300)
        or (op&0xF0FF) in (0x402B,0x400B,0x0023,0x0003) or op in (0x000B,0x002B,0x001B))

def is_store(op):
    return ((op&0xF00F) in (0x2000,0x2001,0x2002,0x2004,0x2005,0x2006,0x0004,0x0005,0x0006) or (op&0xF000)==0x1000
        or (op&0xFF00) in (0x8000,0x8100,0xC000,0xC100,0xC200))

def reachable(data,start,roots):
    """Addresses of the instructions reachable from the roots by following branches; literal pools are not visited."""
    seen=set();stack=list(roots)
    while stack:
        pc=stack.pop()
        while pc not in seen:
            op=le_word(data,pc-start);seen.add(pc);hi=op&0xF000
            if hi==0xA000 or (op&0xFF00) in (0x8D00,0x8F00):
                seen.add(pc+2)
                offset=(op&0x0FFF)-(0x1000 if op&0x0800 else 0) if hi==0xA000 else (op&0xFF)-(0x100 if op&0x80 else 0)
                stack.append(pc+4+2*offset)
                if hi==0xA000: break
                pc+=4;continue
            if (op&0xFF00) in (0x8900,0x8B00):
                stack.append(pc+4+2*((op&0xFF)-(0x100 if op&0x80 else 0)))
            elif op in (0x000B,0x002B) or (op&0xF0FF)==0x402B:
                seen.add(pc+2);break
            pc+=2
    return seen

def literal(data,start,pc,op):
    """The value a PC-relative load at pc reads: mov.l (0xDnxx) or mov.w (0x9nxx), the word sign extended."""
    if (op&0xF000)==0xD000:
        at=((pc&~3)+4+4*(op&0xFF))-start
        return int.from_bytes(data[at:at+4],'little')
    at=pc+4+2*(op&0xFF)-start
    value=le_word(data,at)
    return value|0xFFFF0000 if value&0x8000 else value

def entry_trace(data,start,pc):
    """Interprets the straight-line entry function: returns its store log, its vector base and its status word, and the instruction
    index of each store. Only the forms the compiler emitted for this source are known; any other form is refused."""
    regs={};stores=[];vbr=sr=None;index=0
    def read(n):
        if n not in regs: raise common.Refusal('invalid_metadata: entry register read before write')
        return regs[n]
    while True:
        op=le_word(data,pc-start);n=(op>>8)&15;m=(op>>4)&15;hi=op&0xF000
        if op==0xAFFE: break
        if hi in (0xD000,0x9000): regs[n]=literal(data,start,pc,op)
        elif hi==0xE000: regs[n]=(op&0xFF)|(0xFFFFFF00 if op&0x80 else 0)
        elif hi==0x7000: regs[n]=(read(n)+((op&0xFF)|(-0x100 if op&0x80 else 0)))&0xFFFFFFFF
        elif (op&0xF00F)==0x300C: regs[n]=(read(n)+read(m))&0xFFFFFFFF
        elif (op&0xF00F)==0x6003: regs[n]=read(m)
        elif (op&0xF00F) in (0x2000,0x2001,0x2002):
            width=1<<(op&3);stores.append([width,read(n),read(m)&(0xFFFFFFFF>>(8*(4-width))),index])
        elif hi==0x1000: stores.append([4,(read(n)+4*(op&15))&0xFFFFFFFF,read(m),index])
        elif (op&0xF00F)==0x6002:
            at=read(m)-start
            if not 0<=at<=len(data)-4: raise common.Refusal('invalid_metadata: entry load outside the image')
            regs[n]=int.from_bytes(data[at:at+4],'little')
        elif (op&0xF0FF)==0x402E: vbr=read(n)
        elif (op&0xF0FF)==0x400E: sr=read(n)
        else: raise common.Refusal('invalid_metadata: entry instruction form %04X'%op)
        pc+=2;index+=1
    return stores,vbr,sr

def check_image(data,dis,reviewed):
    """Words, instructions and pinned straight-line distances of the retained image, from the bytes and the disassembly alone."""
    image=reviewed['image'];start=image['load'];rows=listing(dis)
    if len(data)!=image['bytes'] or [le_word(data,0x600+2*i) for i in range(4)]!=TRAMPOLINE:
        raise common.Refusal('invalid_metadata: vector trampoline words')
    if int.from_bytes(data[0x608:0x60c],'little')!=image['handler']:
        raise common.Refusal('invalid_metadata: vector handler literal')
    offset=image['sr_word']-start
    if int.from_bytes(data[offset:offset+4],'little')!=STATUS_WORD:
        raise common.Refusal('invalid_metadata: status register word')
    entry=reachable(data,start,(image['entry'],));handler=reachable(data,start,(image['handler'],));vector=reachable(data,start,(image['vector'],))
    for address in sorted(entry|handler|vector):
        if address not in rows or rows[address][0]!=le_word(data,address-start):
            raise common.Refusal('invalid_metadata: listing differs from the image bytes')
    for address in sorted(entry|handler|vector):
        if not any((rows[address][0]&mask)==match for mask,match in SUPPORTED):
            raise common.Refusal('unsupported_instruction: '+rows[address][1])
    for address in sorted(entry|vector):
        op=rows[address][0]
        if op in (0x001B,) or (op&0xF0FF) in (0x400B,0x4022,0x0003) or (op&0xF000)==0xB000:
            raise common.Refusal('invalid_metadata: call, link-register save or sleep reachable')
    for address in sorted(handler):
        op,text=rows[address]
        if FORBIDDEN_TEXT.search(text) or (op&0xF00F) in (0x0007,0x200E,0x200F,0x3004,0x3005,0x300D,0x2007,0x000F,0x400F) or op==0x0019:
            raise common.Refusal('invalid_metadata: handler uses a multiply, divide, call or register above R7: '+text)
    stores,vbr,sr=entry_trace(data,start,image['entry'])
    if [s[:3] for s in stores]!=ENTRY_STORES or vbr!=LOAD or sr!=STATUS_WORD:
        raise common.Refusal('invalid_metadata: entry store log')
    tstr=[s[3] for s in stores if s[:3]==[1,0xffd80004,1]];marker=[s[3] for s in stores if s[:2]==[4,0x8c030004] and s[2]==1]
    if len(tstr)!=1 or len(marker)!=1 or marker[0]<=tstr[0]:
        raise common.Refusal('invalid_metadata: timer start and marker stores')
    # Handler: the first load reads TCNT0 and the second reads INTEVT, each through a register set by a PC-relative literal; the first
    # two stores write those loaded registers; no branch lies between the handler entry and the second store.
    pcs=sorted(handler);base=image['handler'];sources={};loads=[];slot=[]
    for address in pcs:
        if address<base: continue
        op=rows[address][0];n=(op>>8)&15;m=(op>>4)&15
        if (op&0xF000)==0xD000: sources[n]=literal(data,start,address,op)
        elif (op&0xF00F)==0x6002 and len(loads)<2:
            if m not in sources: raise common.Refusal('invalid_metadata: handler load without a literal address')
            loads.append((address,n,sources[m]))
        elif is_store(op) and len(loads)==2 and len(slot)<2:
            source=m if (op&0xF00F)==0x2002 else (op>>4)&15
            slot.append((address,source))
        if len(slot)==2: break
    if len(loads)<2 or len(slot)<2 or [l[2] for l in loads]!=[TCNT0,INTEVT] or [s[1] for s in slot]!=[l[1] for l in loads]:
        raise common.Refusal('invalid_metadata: handler reads TCNT0 and INTEVT first and stores them')
    for first,last,label in ((image['entry']+2*tstr[0],image['entry']+2*marker[0],'timer start to marker'),(base,slot[1][0],'handler entry to slot stores')):
        for address in range(first,last,2):
            if address not in rows or is_branch(rows[address][0]):
                raise common.Refusal('invalid_metadata: a branch or a literal lies inside the straight-line path: '+label)
    return {'tstr_store_index':tstr[0],'tstr_to_marker':marker[0]-tstr[0],'vector_to_handler':3,
        'handler_to_tcnt_load':(loads[0][0]-base)//2,'tcnt_load_to_store':(slot[0][0]-loads[0][0])//2}

def build(root,toolchain,timeout=60):
    with common.staged_output(root) as guest: build_stage(root,toolchain,guest,timeout)
    admit(root,toolchain,timeout=timeout)
    print('PASS: original video C guest built; bytes='+str(fixture()['image']['bytes']))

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
    if check_image(common.bounded(guest/'guest.bin',65536),(guest/'guest.dis').read_text(),reviewed)!=reviewed['distances']:
        raise common.Refusal('identity_mismatch: pinned path distances')
    if before!=common.tool_id(toolchain,timeout): raise common.Refusal('identity_mismatch: tools changed while building')
    manifest={'schema':1,'fixture_sha256':common.sha(FIXTURE),'sources':reviewed['source_sha256'],
        'recipes':{p:common.sha(ROOT/p) for p in RECIPES},'tools':before,'flags':common.FLAGS,
        'profile':reviewed['profile'],'image':reviewed['image'],'distances':reviewed['distances'],'timing':reviewed['timing'],'rights':common.RIGHTS,'runtime_objects':[],
        'symbols':expected_symbols(reviewed),'artifacts':{p:common.sha(guest/p) for p in common.FILES},
        'build_seconds':time.perf_counter()-start}
    common.write(guest/'manifest.json',manifest)

def expected_symbols(reviewed):
    image=reviewed['image']
    return {'_guest_entry':image['entry'],'__image_start':image['load'],'__image_end':image['load']+image['bytes'],
        '__bss_start':image['bss_start'],'__bss_end':image['bss_end'],'_video_vector':image['vector'],
        '_video_handler':image['handler'],'_video_sr_word':image['sr_word']}

def admit(root,toolchain,selected=None,timeout=60):
    reviewed=fixture();path=Path(selected) if selected else root/'guest/manifest.json'
    if path.is_symlink() or path.resolve()!=root/'guest/manifest.json': raise common.Refusal('invalid_metadata: manifest path')
    data=common.strict(path)
    common.exact_keys(data,('schema','fixture_sha256','sources','recipes','tools','flags','profile','image','distances','timing','rights','runtime_objects','symbols','artifacts','build_seconds'))
    if type(data['schema']) is not int or data['schema']!=1 or data['fixture_sha256']!=common.sha(FIXTURE):
        raise common.Refusal('invalid_metadata: video manifest schema')
    if type(data['build_seconds']) not in (int,float) or not math.isfinite(data['build_seconds']) or data['build_seconds']<0:
        raise common.Refusal('invalid_metadata: build duration')
    expected=expected_symbols(reviewed)
    if data['image']!=reviewed['image'] or data['sources']!=reviewed['source_sha256'] or data['symbols']!=expected or any(type(v) is not int for v in data['symbols'].values()):
        raise common.Refusal('identity_mismatch: guest layout/source')
    if data['recipes']!={p:common.sha(ROOT/p) for p in RECIPES} or data['tools']!=common.tool_id(toolchain,timeout) or data['flags']!=common.FLAGS:
        raise common.Refusal('identity_mismatch: video recipe/tool')
    if data['profile']!='dreamcast-direct-load-video' or data['rights']!=common.RIGHTS or data['runtime_objects']!=[]:
        raise common.Refusal('invalid_metadata: profile/rights/runtime')
    if data['artifacts']!={p:common.sha(root/'guest'/p,65536 if p=='guest.bin' else 16*1024*1024) for p in common.FILES} or common.sha(root/'guest/guest.bin',65536)!=reviewed['image']['sha256']:
        raise common.Refusal('identity_mismatch: video artifact')
    distances=check_image(common.bounded(root/'guest/guest.bin',65536),(root/'guest/guest.dis').read_text(),reviewed)
    if distances!=reviewed['distances'] or data['distances']!=distances:
        raise common.Refusal('identity_mismatch: pinned path distances')
    if data['timing']!=timing():
        raise common.Refusal('identity_mismatch: manifest timing fields differ from the literal file')
    return data

def validate_report(result,image_bytes,identity,data=None):
    if result.returncode!=0 or result.stderr: raise common.Refusal('semantic_mismatch: '+result.stderr)
    try:
        value=json.loads(result.stdout)
        common.exact_keys(value,('schema','status','image_bytes','core_identity','observations','frames','intevt','marker','tstr_index','load_indexes','counters','differences'))
        if type(value['schema']) is not int or value['schema']!=1 or value['status']!='passed' or type(value['image_bytes']) is not int or value['image_bytes']!=image_bytes or value['core_identity']!=identity:
            raise ValueError('identity')
        if value['observations']!=OBSERVATIONS or value['frames']!=FRAMES or value['intevt']!=ORACLE['intevt'] or value['marker']!=1: raise ValueError('observations')
        loads=value['load_indexes'];counters=value['counters'];differences=value['differences']
        if (any(type(n) is not int for n in [value['tstr_index']]+loads+counters+differences) or len(loads)!=FRAMES or len(counters)!=FRAMES or len(differences)!=FRAMES-1
            or loads!=sorted(set(loads)) or differences!=[b-a for a,b in zip(loads,loads[1:])] or counters!=sorted(set(counters),reverse=True)):
            raise ValueError('timer report')
        if data is not None:
            t=data['timing'];d=data['distances']
            if value['tstr_index']!=d['tstr_store_index'] or any(not t['band_low']<=n<=t['band_high'] for n in differences): raise ValueError('timer relation')
            # The relation is recomputed here from the reported instants and the divisor, apart from the consumer's own check.
            if counters!=[0xFFFFFFFF-(load-(d['tstr_store_index']+1))//t['divisor'] for load in loads]: raise ValueError('counter relation')
    except (ValueError,KeyError,TypeError) as error: raise common.Refusal('missing_output: video protocol') from error
    return value

def control_image(root,data):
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

def profile_fault_pc(root):
    """The address of the entry store to the faulting register, from the admitted disassembly: the store follows the literal load of its address."""
    rows=listing((root/'guest/guest.dis').read_text());tag='! '+format(PROFILE_FAULT,'08x')
    loads=[a for line in (root/'guest/guest.dis').read_text().splitlines() if tag in line and (found:=INSTRUCTION.match(line)) and (a:=int(found.group(1),16))]
    if len(loads)!=1 or not (rows[loads[0]+2][0]&0xF00F)==0x2002: raise common.Refusal('invalid_metadata: profile fault store in the disassembly')
    return loads[0]+2

def longer_band(data):
    """A band for a frame of 625 lines instead of 525: the declared band scaled by 625/525, low rounded down and high rounded up."""
    t=data['timing']
    return t['band_low']*625//525,-(-t['band_high']*625//525)

def verify(root,toolchain,controls=False,identity=None,core_build=None,configuration='Release',timeout=60):
    data=admit(root,toolchain,timeout=timeout)
    if core_build is not None:
        common.checked(['cmake','--build',core_build,'--config',configuration,'--parallel','2'],timeout)
        common.checked([sys.executable,'-I',ROOT/'tests/test_package.py',ROOT,core_build,configuration,'/usr/bin/cc',
            '--compiled-manifest',toolchain/'guest/manifest.json','--interactive-manifest',ROOT/'build-phase10/guest/manifest.json',
            '--paced-manifest',ROOT/'build-phase14/guest/manifest.json','--float-manifest',ROOT/'build-phase19/guest/manifest.json',
            '--video-manifest',root/'guest/manifest.json'],timeout)
    cases=[];refused=0
    frames=root/'frames'
    if frames.is_symlink(): raise common.Refusal('invalid_metadata: frames directory link')
    frames.mkdir(exist_ok=True)
    digest=hashlib.sha256(frame_model(ORACLE,FRAMES)).hexdigest()
    stalled=control_image(root,data) if controls else None
    for lane in ('installed','relocated'):
        record=common.strict(root/('consumer-'+lane+'.json'))
        common.exact_keys(record,('executable','core_identity','executable_sha256','core_sources'))
        if record['core_sources']!={p:common.sha(ROOT/p) for p in CORE_SOURCES} or (identity and record['core_identity']!=identity):
            raise common.Refusal('identity_mismatch: current Core')
        executable=Path(record['executable'])
        if not executable.resolve().is_relative_to(toolchain/'consumers') or common.sha(executable,256*1024*1024)!=record['executable_sha256']:
            raise common.Refusal('identity_mismatch: retained video consumer')
        frame=common.output_path(frames/(lane+'.bin'))
        base=[executable,root/'guest/guest.bin',str(data['image']['bytes']),frame]
        result=common.execute(base+consumer_args(data),timeout)
        value=validate_report(result,data['image']['bytes'],record['core_identity'],data)
        if frame.stat().st_size!=FRAME_BYTES: raise common.Refusal('missing_output: video frame file')
        if common.sha(frame)!=digest: raise common.Refusal('semantic_mismatch: frame digest differs from the independent model in lane '+lane)
        cases.append({'name':lane,'status':'passed','report':value,'core_identity':record['core_identity'],'frame_sha256':common.sha(frame),
            'stdout':result.stdout,'stderr':result.stderr,'exit_code':result.returncode})
        print('OBSERVED video '+lane+' tstr_index='+str(value['tstr_index'])+' load_indexes='+str(value['load_indexes'])+' counters='+str(value['counters'])+' differences='+str(value['differences']))
        if controls:
            for mode,expected,reason in CONTROLS:
                if mode=='no-tick': chosen=[executable,stalled,str(data['image']['bytes']),frames/(lane+'-no-tick.bin')]+consumer_args(data)
                elif mode=='wrong-band': chosen=base+consumer_args(data,longer_band(data))
                elif mode=='wrong-divisor': chosen=base+consumer_args(data,None,None,WRONG_DIVISOR)
                else: chosen=base+consumer_args(data,None,mode)
                result=common.execute(chosen,timeout)
                if result.returncode!=expected or not result.stderr.startswith(reason+':') or result.stdout:
                    raise common.Refusal('harness_error: video negative reason '+lane+'-'+mode+' exit='+str(result.returncode)+' '+result.stderr)
                if mode=='unsupported-profile':
                    if (PROFILE_STOP not in result.stderr or 'fault='+format(PROFILE_FAULT,'08x') not in result.stderr
                        or 'pc='+format(profile_fault_pc(root),'08x') not in result.stderr):
                        raise common.Refusal('harness_error: video profile control stop kind or fault address: '+result.stderr)
                cases.append({'name':lane+'-'+mode,'status':'expected_failure','exit_code':result.returncode,'stderr':result.stderr})
                print('CONTROL video '+lane+'-'+mode+' reason='+reason+' exit='+str(result.returncode));refused+=1
    if cases[0]['frame_sha256']!=[c for c in cases if c['name']=='relocated'][0]['frame_sha256']: raise common.Refusal('semantic_mismatch: lanes differ')
    report={'schema':1,'status':'passed','manifest_sha256':common.sha(root/'guest/manifest.json'),
        'image_sha256':data['image']['sha256'],'frame_sha256':digest,'cases':cases}
    common.write(root/('video-controls.json' if controls else 'video-positive.json'),report)
    print('PASS: video_guest_contract installed relocated controls='+str(refused)+'/10' if controls else 'PASS: level-6 video C installed/relocated journey')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=('build','admit','verify-positive','verify-controls'))
    p.add_argument('--scratch',default=SCRATCH);p.add_argument('--toolchain',default='build-phase9')
    p.add_argument('--timeout',type=int,default=60);p.add_argument('--identity-file',type=Path)
    p.add_argument('--core-build',type=Path);p.add_argument('--configuration',default='Release')
    a=p.parse_args()
    if not 1<=a.timeout<=60:p.error('timeout must be 1..60')
    try:
        root=workspace(a.scratch);tools=common.workspace(a.toolchain)
        if a.action=='build':build(root,tools,a.timeout)
        elif a.action=='admit':admit(root,tools,timeout=a.timeout);print('PASS: video admission')
        else:
            verify(root,tools,a.action=='verify-controls',common.bounded(a.identity_file,256).decode().strip() if a.identity_file else None,a.core_build,a.configuration,a.timeout)
    except (common.Refusal,OSError,ValueError,KeyError,TypeError) as error:print(str(error),file=sys.stderr);return 1
    return 0
if __name__=='__main__':raise SystemExit(main())
