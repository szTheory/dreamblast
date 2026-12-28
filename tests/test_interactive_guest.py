"""Independent strict admission and observation-protocol controls, no desktop."""
import argparse
import copy
import importlib.util
import json
import os
import tempfile
from pathlib import Path
import subprocess
import sys

if not __debug__: raise RuntimeError('Assertions must be enabled')
ROOT=Path(__file__).resolve().parent.parent
spec=importlib.util.spec_from_file_location('interactive',ROOT/'tools/interactive_guest.py')
guest=importlib.util.module_from_spec(spec);spec.loader.exec_module(guest)

def refuses(call,reason=None):
    try: call()
    except (ValueError,OSError) as error:
        if reason: assert reason in str(error),(reason,str(error))
    else: raise AssertionError('negative control passed')

def main(selected):
    root=guest.workspace(selected.parent.parent if selected else 'build-phase10')
    tools=guest.common.workspace('build-phase9')
    manifest=root/'guest/manifest.json';original=manifest.read_bytes()
    data=guest.admit(root,tools,manifest)
    try:
        mutations=[]
        for key,value in (('schema',True),('runtime_objects',['libgcc']),('build_seconds',-1),('build_seconds',True)):
            bad=copy.deepcopy(data);bad[key]=value;mutations.append(json.dumps(bad).encode())
        for name,path,value in (('layout',['image','entry'],0x8c010002),('poll',['symbols','__bss_end'],0x8c020004),
                               ('rights',['rights','redistribution'],'approved'),('tool',['tools','bogus'],{})):
            bad=copy.deepcopy(data);bad[path[0]][path[1]]=value;mutations.append(json.dumps(bad).encode())
        mutations.extend((b'{"schema":1,"schema":1}',b'x'*65537,b'\xff',original+b' {}'))
        for payload in mutations:
            manifest.write_bytes(payload);refuses(lambda:guest.admit(root,tools,manifest))
    finally:manifest.write_bytes(original)
    # A planted output link must refuse before a compiler or Python write can
    # touch its outside target. Preserve all admitted files after each control.
    with tempfile.TemporaryDirectory() as outside:
        victim=Path(outside)/'untouched';victim.write_bytes(b'outside sentinel')
        for name in (*guest.common.FILES,'manifest.json'):
            output=root/'guest'/name;saved=output.read_bytes();output.unlink()
            try:
                output.symlink_to(victim)
                refuses(lambda:guest.build(root,tools,1),'owned regular file')
                assert victim.read_bytes()==b'outside sentinel'
            finally:
                output.unlink();output.write_bytes(saved)
        output=root/'guest/guest.map';saved=output.read_bytes();output.unlink()
        try:
            os.link(victim,output)
            refuses(lambda:guest.build(root,tools,1),'owned regular file')
            assert victim.read_bytes()==b'outside sentinel'
        finally:output.unlink();output.write_bytes(saved)
    image=root/'guest/guest.bin';raw=image.read_bytes()
    try:
        image.write_bytes(raw[:-1]);refuses(lambda:guest.admit(root,tools),'identity_mismatch')
        image.write_bytes(b'x'*65537);refuses(lambda:guest.admit(root,tools),'byte bound')
    finally:image.write_bytes(raw)
    link=root/'guest/manifest-link.json'
    assert not link.exists()
    try:
        link.symlink_to(manifest);refuses(lambda:guest.admit(root,tools,link),'manifest path')
    finally:link.unlink()
    refuses(lambda:guest.workspace('../build-phase10'),'containment')
    positive={'schema':1,'status':'passed','image_bytes':216,'core_identity':'test-core',
              'observations':sorted(guest.OBSERVATIONS),'polls':[1,3,4],'retired':[1173,3443,4577]}
    def result(value,code=0,stderr=''):
        return subprocess.CompletedProcess([],code,json.dumps(value),stderr)
    guest.validate_report(result(positive),216,'test-core')
    for key,value in (('core_identity','stale'),('observations',[]),('observations',sorted(guest.OBSERVATIONS)*2),
                      ('polls',[1,2,3]),('retired',[True,3443,4577]),('schema',True),('status','skipped')):
        bad=copy.deepcopy(positive);bad[key]=value
        refuses(lambda:guest.validate_report(result(bad),216,'test-core'))
    # Real child output is required: an empty successful process cannot qualify.
    empty=guest.common.execute([sys.executable,'-I','-c','pass'])
    refuses(lambda:guest.validate_report(empty,216,'test-core'),'missing_output')
    refuses(lambda:guest.common.execute([sys.executable,'-I','-c','import time;time.sleep(3)'],.1),'timeout')
    refuses(lambda:guest.common.execute([root/'missing-interactive-child']),'harness_error')
    guest.admit(root,tools,manifest)
    print('PASS: continuing C admission and independent lifecycle protocol controls')

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--manifest',type=Path)
    main(parser.parse_args().manifest)
