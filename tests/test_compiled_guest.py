"""Independent boundary/control tests for the compiled-C journey (stdlib)."""
import argparse
import copy
import importlib.util
import io
import json
import os
from pathlib import Path
import sys
import tarfile
import tempfile
import time

if not __debug__: raise RuntimeError('Assertions must be enabled')
ROOT=Path(__file__).resolve().parent.parent
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path)
    value=importlib.util.module_from_spec(spec);spec.loader.exec_module(value);return value
artifact=module('artifact',ROOT/'tools/compiled_artifact.py')
bootstrap=module('bootstrap',ROOT/'tools/compiled_guest.py')
def refuses(call,reason=None):
    try: call()
    except (artifact.Refusal,bootstrap.Stop,ValueError,OSError) as error:
        if reason is not None: assert reason in str(error),(reason,str(error))
    else: raise AssertionError('control unexpectedly passed')

def toolchain():
    with tempfile.TemporaryDirectory(prefix='build-compiled-test-',dir=ROOT) as temporary:
        root=Path(temporary);(root/'logs').mkdir()
        lock=bootstrap.strict_json(ROOT/'tools/sh4-toolchain.json');bootstrap.validate_lock(lock)
        for key,value in (('make_jobs',3),('make_jobs',True),('elapsed_seconds',5401)):
            bad=copy.deepcopy(lock);bad['budget'][key]=value
            refuses(lambda:bootstrap.validate_lock(bad))
        bad=copy.deepcopy(lock);bad['unknown']=1;refuses(lambda:bootstrap.validate_lock(bad))
        bad=copy.deepcopy(lock);bad['archives']['gcc']['checksum']='0';refuses(lambda:bootstrap.validate_lock(bad))
        budget={'started_epoch':1000,'deadline_epoch':6400,'duration_seconds':5400,'make_jobs':2,'scratch_bytes':12884901888}
        bootstrap.validate_budget(budget,2000)
        for key,value in (('deadline_epoch',6401),('started_epoch',2001),('make_jobs',3),('duration_seconds',True)):
            bad=copy.deepcopy(budget);bad[key]=value;refuses(lambda:bootstrap.validate_budget(bad,2000))
        p=root/'input.json'
        for payload in (b'{"a":1,"a":2}',b'x'*65537,b'{"a":NaN}'):
            p.write_bytes(payload);refuses(lambda:bootstrap.strict_json(p))
        state={'root':root,'started_epoch':time.time(),'deadline_epoch':time.time()+15,
            'scratch_bytes':1024*1024,'result_path':root/'result.json',
            'result':{'host':{'peak_rss_measurement_available':False},'stages':[]}}
        bootstrap.write_json(state['result_path'],state['result'])
        (root/'internal').symlink_to(root/'logs',target_is_directory=True)
        assert bootstrap.tree_bytes(root)>0
        (root/'external').symlink_to(ROOT,target_is_directory=True)
        refuses(lambda:bootstrap.tree_bytes(root),'escapes');(root/'external').unlink()
        for index,name in enumerate(('source/../escape','/source/file','wrong/file')):
            archive=root/('bad'+str(index)+'.tar')
            with tarfile.open(archive,'w') as stream:
                info=tarfile.TarInfo(name);info.size=1;stream.addfile(info,io.BytesIO(b'x'))
            refuses(lambda:bootstrap.safe_extract(archive,root/('out'+str(index)),'source',100,state))
        archive=root/'oversized.tar'
        with tarfile.open(archive,'w') as stream:
            info=tarfile.TarInfo('source/configure');info.size=20;stream.addfile(info,io.BytesIO(b'x'*20))
        refuses(lambda:bootstrap.safe_extract(archive,root/'large','source',10,state),'expanded')
        bootstrap.run_child('positive',[sys.executable,'-c','print("actual child")'],root,state,os.environ.copy())
        assert state['result']['stages'][-1]['exit_code']==0
        # Child and grandchild both stay in the owned group. Heartbeat must stop
        # even when the grandchild ignores the initial termination signal.
        beat=root/'heartbeat'
        child='import signal,time;from pathlib import Path;signal.signal(signal.SIGTERM,signal.SIG_IGN);p=Path('+repr(str(beat))+');exec("while True:\\n p.write_text(str(time.time()));time.sleep(.03)")'
        leader='import subprocess,sys,time;subprocess.Popen([sys.executable,"-c",'+repr(child)+']);time.sleep(20)'
        state['deadline_epoch']=time.time()+1.5
        refuses(lambda:bootstrap.run_child('timeout',[sys.executable,'-c',leader],root,state,os.environ.copy()),'deadline')
        assert beat.is_file();last=beat.read_text();time.sleep(.3);assert beat.read_text()==last,'owned descendant survived'
        refuses(lambda:artifact.execute([sys.executable,'-I','-c','import os;os.write(1,b"x"*2097152)'],3),'output bound')
    print('PASS: compiled_toolchain_contract actual resource/archive/child boundaries')

def admission(selected=None):
    root=artifact.workspace(selected.parent.parent if selected else 'build-phase9')
    manifest=root/'guest/manifest.json'
    original=artifact.bounded(manifest,65536)
    value=artifact.admit(root,manifest)
    # Shared private-stage publishing must protect the original tracer too.
    with tempfile.TemporaryDirectory() as outside:
        victim=Path(outside)/'sentinel';victim.write_bytes(b'outside sentinel')
        for name in (*artifact.FILES,'manifest.json'):
            target=root/'guest'/name;saved=target.read_bytes();target.unlink()
            try:
                target.symlink_to(victim)
                refuses(lambda:artifact.build(root,1),'owned regular file')
                assert victim.read_bytes()==b'outside sentinel'
            finally:target.unlink();target.write_bytes(saved)
        target=root/'guest/guest.map';saved=target.read_bytes();target.unlink()
        try:
            os.link(victim,target)
            refuses(lambda:artifact.build(root,1),'owned regular file')
            assert victim.read_bytes()==b'outside sentinel'
        finally:target.unlink();target.write_bytes(saved)
        for name in ('toolchain-attestation.json','compiled-positive.json','compiled-controls.json'):
            target=root/name;saved=target.read_bytes() if target.exists() else None
            target.unlink(missing_ok=True)
            try:
                target.symlink_to(victim)
                refuses(lambda:artifact.write(target,{}),'owned regular file')
                assert victim.read_bytes()==b'outside sentinel'
            finally:
                target.unlink()
                if saved is not None:target.write_bytes(saved)
    source_records=root/'sources/.verified-sources.json';saved_sources=source_records.read_bytes()
    try:
        for key,replacement in (('tree_sha256','0'*64),('path','gcc-substituted')):
            modified=json.loads(saved_sources);modified['gcc'][key]=replacement
            source_records.write_text(json.dumps(modified))
            refuses(lambda:artifact.attest_tools(root),'bootstrap extraction')
    finally: source_records.write_bytes(saved_sources)
    binary=root/'prefix/bin/sh-elf-gcc';original_tool=binary.read_bytes()
    marker=root/'guest/substitution-executed'
    assert not marker.exists()
    try:
        binary.write_text('#!/bin/sh\ntouch "'+str(marker)+'"\nexit 0\n')
        refuses(lambda:artifact.tool_id(root),'tool substitution')
        refuses(lambda:artifact.build(root),'tool substitution')
        assert not marker.exists(),'foreign compiler was executed before identity refusal'
    finally: binary.write_bytes(original_tool)
    try:
        mutations=[]
        for key,v in (('schema',True),('schema',2),('runtime_objects',['libgcc']),('build_seconds',float('inf'))):
            bad=copy.deepcopy(value);bad[key]=v;mutations.append(json.dumps(bad).encode())
        bad=copy.deepcopy(value);bad['unknown']=1;mutations.append(json.dumps(bad).encode())
        bad=copy.deepcopy(value);bad['rights']['redistribution']='approved';mutations.append(json.dumps(bad).encode())
        bad=copy.deepcopy(value);bad['image']['entry']+=2;mutations.append(json.dumps(bad).encode())
        bad=copy.deepcopy(value);bad['symbols']['__bss_end']+=4;mutations.append(json.dumps(bad).encode())
        mutations.extend((b'\xff',b'x'*65537,b'{"schema":1,"schema":1}',original+b' {}'))
        for payload in mutations:
            manifest.write_bytes(payload);refuses(lambda:artifact.admit(root,manifest))
        manifest.write_bytes(original)
        image=root/'guest/guest.bin';raw=image.read_bytes()
        try:
            image.write_bytes(raw[:-1]);refuses(lambda:artifact.admit(root,manifest),'identity_mismatch')
            image.write_bytes(b'x'*65537);refuses(lambda:artifact.admit(root,manifest),'byte bound')
        finally: image.write_bytes(raw)
        fifo=root/'guest/probe-fifo'
        if hasattr(os,'mkfifo'):
            os.mkfifo(fifo)
            try: refuses(lambda:artifact.bounded(fifo,32),'non-regular')
            finally: fifo.unlink()
    finally: manifest.write_bytes(original)
    artifact.admit(root,manifest)
    source_attestation_content()
    print('PASS: compiled_guest_admission bounded strict identity/range/rights controls')

def source_attestation_content():
    """Exercise real source digests on tiny trees without rescanning the toolchain."""
    lock=bootstrap.strict_json(ROOT/'tools/sh4-toolchain.json')
    retained=artifact.strict(ROOT/'build-phase9/bootstrap.json')
    original_run_path=artifact.runpy.run_path
    original_installed_hashes=artifact.installed_hashes
    digest_calls=[]
    def tracked_run_path(path):
        helpers=original_run_path(path)
        if Path(path)==ROOT/'tools/compiled_guest.py':
            actual=helpers['source_tree_digest']
            def tracked_digest(source_path):
                result=actual(source_path)
                digest_calls.append(Path(source_path).name)
                return result
            helpers['source_tree_digest']=tracked_digest
        return helpers
    with tempfile.TemporaryDirectory(prefix='build-phase11-tiny-source-',dir=ROOT) as temporary:
        scratch=Path(temporary)
        sources=scratch/'sources';sources.mkdir()
        host=retained['host']
        source_records={};extractions=[];stages=[]
        for component in ('binutils','gcc'):
            spec=lock['archives'][component]
            name='binutils-tiny' if component=='binutils' else 'gcc-tiny'
            source_path=sources/name;source_path.mkdir()
            (source_path/'configure').write_bytes((component+' configure fixture\n').encode())
            (source_path/'README.fixture').write_bytes((component+' tiny source bytes\n').encode())
            tree_digest=bootstrap.source_tree_digest(source_path)
            expanded_bytes=sum(path.stat().st_size for path in source_path.rglob('*') if path.is_file())
            source_records[component]={'path':name,'archive_sha256':spec['checksum'],
                'tree_sha256':tree_digest,'expanded_bytes':expanded_bytes}
            extractions.append({'archive':spec['filename'],'expanded_bytes':expanded_bytes,
                'source_path':str(source_path.relative_to(ROOT)),'source_tree_sha256':tree_digest,
                'digest_verified':True})
            substitutions={'{prefix}':str(scratch/'prefix'),'{gmp}':host['gmp']['prefix'],
                '{mpfr}':host['mpfr']['prefix'],'{mpc}':host['mpc']['prefix']}
            configure=[str(source_path/'configure')]
            for flag in lock['configure'][component]:
                for key,value in substitutions.items(): flag=flag.replace(key,value)
                configure.append(flag)
            required={component+'-configure':configure}
            required.update({component+'-make-'+target:['make','-j2',target]
                for target in lock['configure'][component+'_build_targets']})
            for stage_name,argv in required.items():
                stages.append({'name':stage_name,'exit_code':0,'argv':argv,
                    'cwd':str((scratch/'build'/component).relative_to(ROOT))})
        (sources/'.verified-sources.json').write_text(json.dumps(source_records))
        fixture_record=dict(retained)
        fixture_record.update({'pins':{component:{'url':lock['archives'][component]['metadata_url'],
            'filename':lock['archives'][component]['filename'],
            'algorithm':lock['archives'][component]['checksum_algorithm'],
            'digest':lock['archives'][component]['checksum'],'verified':True}
            for component in ('binutils','gcc')},'extractions':extractions,'stages':stages})
        (scratch/'bootstrap.json').write_text(json.dumps(fixture_record))
        gcc_content=sources/'gcc-tiny/README.fixture';original=gcc_content.read_bytes()
        def controlled_tool_seam(_root):
            raise artifact.Refusal('controlled installed-tool seam after both source digests')
        artifact.runpy.run_path=tracked_run_path
        artifact.installed_hashes=controlled_tool_seam
        try:
            gcc_content.write_bytes(b'content substituted after metadata recording\n')
            refuses(lambda:artifact.attest_tools(scratch),'identity_mismatch: retained source')
            assert digest_calls==['binutils-tiny','gcc-tiny'],digest_calls
            gcc_content.write_bytes(original)
            assert gcc_content.read_bytes()==original
            digest_calls.clear()
            try: artifact.attest_tools(scratch)
            except artifact.Refusal as error:
                assert str(error)=='controlled installed-tool seam after both source digests',str(error)
            else: raise AssertionError('unchanged tiny source fixture bypassed the installed-tool seam')
            assert digest_calls==['binutils-tiny','gcc-tiny'],digest_calls
        finally:
            gcc_content.write_bytes(original)
            artifact.runpy.run_path=original_run_path
            artifact.installed_hashes=original_installed_hashes

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--group',choices=('toolchain','admission'),required=True)
    parser.add_argument('--manifest',type=Path)
    args=parser.parse_args();toolchain() if args.group=='toolchain' else admission(args.manifest)
