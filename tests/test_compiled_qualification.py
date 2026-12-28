"""Portable qualification seams; synthetic records are never execution evidence."""
import argparse
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

ROOT=Path(__file__).resolve().parent.parent

def load(name,file):
    spec=importlib.util.spec_from_file_location(name,ROOT/file)
    value=importlib.util.module_from_spec(spec);sys.modules[name]=value;spec.loader.exec_module(value);return value
q=load('qualifier','tools/qualify_compiled.py')
native_tests=load('native_record_factory','tests/test_interactive_host.py')
old_host_tests=load('old_native_record_factory','tests/test_host_check.py')
IDENTITY='dreamblast-'+'a'*64

def control_record(continuing=False,identity=IDENTITY):
    observations=['neutral','pressed','released','reset_replay','isolation','refused_load','canaries','mid_iteration']
    report={'schema':1,'status':'passed','image_bytes':216,'core_identity':identity,
            'observations':observations,'polls':[1,3,4],'retired':[1173,3443,4577]}
    rows=[]
    for name in ('installed','relocated'):
        stdout=json.dumps(report) if continuing else 'PASS: compiled_guest neutral=1280 pressed=1280 bytes=172\n'
        rows.append(dict(name=name,status='passed',exit_code=0,stderr='',stdout=stdout,core_identity=identity))
        for mode,code,reason in (('wrong-pixel',77,'semantic_mismatch'),('unsupported',75,'unsupported_instruction')):
            rows.append(dict(name=name+'-'+mode,status='expected_failure',exit_code=code,stdout='',stderr=reason+': actual refusal'))
    if not continuing:
        for name,code in (('stale_metadata',1),('foreign_archive',73)):
            rows.append(dict(name=name,status='expected_failure',exit_code=code,observed=True))
        rows.append(dict(name='missing_artifact',status='expected_failure',exit_code=74,stderr='missing_artifact\n'))
        rows.append(dict(name='missing_output',status='expected_failure',exit_code=0,stdout=''))
        for name in ('timeout','harness_error'):
            rows.append(dict(name=name,status='expected_failure',detail=name+': controlled failure'))
    return dict(schema=1,status='passed',manifest_sha256='b'*64,image_sha256='c'*64,cases=rows)

def archive(date=b'1234567890  '):
    # Bounded original test bytes, including one known BSD symbol-index header.
    return b'!<arch>\n'+b'#1/20           '+date+b'0     0     100644  20        `\n'+b'__.SYMDEF SORTED\0\0\0\0'+b'original test payload'

class QualificationTests(unittest.TestCase):
    def test_exact_controls_and_all_observations(self):
        for continuing in (False,True):
            value=control_record(continuing)
            self.assertTrue(q.validate_controls(value,IDENTITY,'c'*64,'b'*64,continuing))
            for mutation in ('missing','duplicate','unknown','skipped','wrong_reason','wrong_identity','wrong_manifest','empty_output','nontext_stdout','nontext_stderr','null_stdout','null_stderr','missing_stderr'):
                bad=copy.deepcopy(value)
                if mutation=='missing':bad['cases'].pop()
                elif mutation=='duplicate':bad['cases'].append(copy.deepcopy(bad['cases'][0]))
                elif mutation=='unknown':bad['cases'][-1]['name']='unselected'
                elif mutation=='skipped':bad['cases'][0]['status']='skipped'
                elif mutation=='wrong_reason':bad['cases'][1]['stderr']='unrelated_failure'
                elif mutation=='wrong_identity':
                    if continuing:
                        body=json.loads(bad['cases'][0]['stdout']);body['core_identity']='stale';bad['cases'][0]['stdout']=json.dumps(body)
                    else:bad['cases'][0]['core_identity']='stale'
                elif mutation=='wrong_manifest':bad['manifest_sha256']='stale'
                elif mutation=='empty_output':bad['cases'][0]['stdout']=''
                elif mutation=='nontext_stdout':bad['cases'][0]['stdout']=[]
                elif mutation=='nontext_stderr':bad['cases'][1]['stderr']=False
                elif mutation=='null_stdout':bad['cases'][0]['stdout']=None
                elif mutation=='null_stderr':bad['cases'][0]['stderr']=None
                elif mutation=='missing_stderr':bad['cases'][0].pop('stderr')
                with self.assertRaises(ValueError,msg=mutation):q.validate_controls(bad,IDENTITY,'c'*64,'b'*64,continuing)
        value=control_record()
        for name,field,bad_value in (('missing_artifact','exit_code',1),('missing_artifact','stderr','unrelated_failure'),('missing_artifact','stderr',None),('missing_output','exit_code',1),('missing_output','stdout','unexpected output'),('missing_output','stdout',None)):
            bad=copy.deepcopy(value);row=next(row for row in bad['cases'] if row['name']==name);row[field]=bad_value
            with self.assertRaises(ValueError,msg=name+field):q.validate_controls(bad,IDENTITY,'c'*64,'b'*64)
    def test_old_parent_reads_repository_relative_child_reports(self):
        # Real parent validator and actual child files; deliberately incomplete
        # scene is a separate refusal. This is a path-boundary test, not runtime proof.
        with tempfile.TemporaryDirectory(dir=ROOT) as temporary:
            base=Path(temporary);run='a'*32;folder=base/'runs'/run;folder.mkdir(parents=True)
            (base/'latest-run.txt').write_text(run+'\n')
            factory=old_host_tests.HostEvidenceTests();factory.root=folder;factory.run_id=run
            parent=factory.valid_report()
            for child in parent['native_processes']:
                child['report']=str((folder/child['report']).relative_to(ROOT))
            (folder/'report.json').write_text(json.dumps(parent))
            (folder/'scene-qualification.json').write_text('{"schema":1}')
            with self.assertRaises(q.Refusal) as refused:q.old_native(base,{})
            self.assertIn('scene qualification',str(refused.exception))
            self.assertNotIn('native child report artifact is absent',str(refused.exception))
            child=folder/'installed-native.json';raw=json.loads(child.read_text());raw['pid']=999;child.write_text(json.dumps(raw))
            with self.assertRaises(q.Refusal) as refused:q.old_native(base,{})
            self.assertIn('native child report has stale run/PID/executable identity',str(refused.exception))
    def test_archive_date_is_the_only_permitted_difference(self):
        first=archive();second=archive(b'1234567891  ')
        self.assertEqual(q.archive_relation(first,first),'byte-identical')
        self.assertEqual(q.archive_relation(first,second),'identical-except-BSD-symbol-index-timestamp')
        # Every non-date byte matters, including owner/mode/header/object payload.
        for offset in list(range(24))+list(range(36,len(first))):
            bad=bytearray(second);bad[offset]^=1
            with self.assertRaises(ValueError,msg=str(offset)):q.archive_relation(first,bytes(bad))
        for bad in (second[:-1],second[:24]+b'x'*12+second[36:],b'foreign archive'):
            with self.assertRaises(ValueError):q.archive_relation(first,bad)
    def test_bounded_ambiguous_nonregular_and_linked_json(self):
        with tempfile.TemporaryDirectory(dir=ROOT) as folder:
            folder=Path(folder);source=folder/'data.json'
            for payload in (b'{"schema":1,"schema":1}',b'{"x":NaN}',b'{"x":1e999}',b'{"x":'+b'9'*80+b'}',b'[]',b'x'*1048577,b'\xff'):
                source.write_bytes(payload)
                with self.assertRaises(ValueError):q.read_json(source)
            source.write_text('{"schema":1}');self.assertEqual(q.read_json(source),{'schema':1})
            link=folder/'link.json';link.symlink_to(source)
            with self.assertRaises(ValueError):q.read_json(link)
            with self.assertRaises(ValueError):q.path(folder/'..'/'escape')
    def test_complete_canonical_profiles_and_required_evidence_refusals(self):
        with tempfile.TemporaryDirectory(dir=ROOT) as temporary:
            folder=Path(temporary);toolchain=folder/'tools';scratch=folder/'scene'
            for root in (toolchain,scratch):
                (root/'guest').mkdir(parents=True);(root/'guest/manifest.json').write_text('{"schema":1}')
            data={'image':{'sha256':'c'*64}}
            required=q.read_json(ROOT/'tests/required-suites.json')['required']
            for config,sanitizers,identity in (('Release','OFF',IDENTITY),('Debug','ON','dreamblast-'+'d'*64)):
                build=folder/config;(build/'evidence').mkdir(parents=True)
                targets={'compiler':'AppleClang','compiler_version':'21','sanitizers':sanitizers}
                for target in ('archive','runner','benchmark','elf_archive'):
                    output=build/target;output.write_bytes(('original synthetic '+target).encode());targets[target]=str(output)
                (build/('targets-'+config+'.json')).write_text(json.dumps(targets))
                (build/('identity-'+config+'.txt')).write_text(identity+'\n')
                (build/'CMakeCache.txt').write_text('CMAKE_C_COMPILER:FILEPATH=/usr/bin/clang\n')
                junit=build/'evidence/ctest.xml'
                junit.write_text('<testsuite tests="'+str(len(required))+'" failures="0" errors="0" skipped="0">'+
                    ''.join('<testcase name="'+name+'" status="run" time="0.01"/>' for name in required)+'</testsuite>')
                record=dict(schema=1,outcome='passed',configuration=config,run_id='e'*32,
                    build_identity=identity,executed=required,started_monotonic_ns=10,finished_monotonic_ns=20,
                    started_unix_ns=time.time_ns()-2000000000,ended_unix_ns=time.time_ns()-1000000000,total_seconds=1.0,
                    artifacts=q.measure.artifact_hashes(targets))
                for continuing,label,root in ((False,'compiled_guest',toolchain),(True,'interactive_guest',scratch)):
                    controls=control_record(continuing,identity);controls['manifest_sha256']=q.sha(root/'guest/manifest.json')
                    file=build/'evidence'/('interactive-controls.json' if continuing else 'compiled-controls.json');file.write_text(json.dumps(controls))
                    record[label]=dict(image_sha256='c'*64,manifest_sha256=controls['manifest_sha256'],controls_sha256=q.sha(file),observations=sorted(q.INTERACTIVE_CASES if continuing else q.COMPILED_CASES))
                file=build/'evidence/check.json';file.write_text(json.dumps(record))
                self.assertEqual(q.canonical(build,config,data,data,toolchain,scratch)['configuration'],config)
                for kind in ('unknown_schema','skipped','missing_suite','duplicate_suite','wrong_config','wrong_control_reason','missing_junit','bad_duration','zero_duration','text_duration'):
                    bad=copy.deepcopy(record);xml=junit.read_bytes();controls_file=build/'evidence/compiled-controls.json';saved=controls_file.read_bytes()
                    if kind=='unknown_schema':bad['schema']=True
                    elif kind=='skipped':bad['outcome']='skipped'
                    elif kind=='missing_suite':bad['executed']=bad['executed'][:-1]
                    elif kind=='duplicate_suite':bad['executed']=bad['executed']+[bad['executed'][0]]
                    elif kind=='wrong_config':bad['configuration']='foreign'
                    elif kind=='wrong_control_reason':
                        rows=json.loads(saved);rows['cases'][1]['stderr']='unrelated_failure';controls_file.write_text(json.dumps(rows));bad['compiled_guest']['controls_sha256']=q.sha(controls_file)
                    elif kind=='missing_junit':junit.unlink()
                    elif kind=='bad_duration':bad['total_seconds']=True
                    elif kind=='zero_duration':bad['total_seconds']=0
                    elif kind=='text_duration':bad['total_seconds']='invalid'
                    file.write_text(json.dumps(bad))
                    try:
                        with self.assertRaises(ValueError,msg=config+kind):q.canonical(build,config,data,data,toolchain,scratch)
                    finally:junit.write_bytes(xml);controls_file.write_bytes(saved)
                file.write_text(json.dumps(record));self.assertTrue(q.canonical(build,config,data,data,toolchain,scratch))
    def native_bundle(self,folder):
        scratch=folder/'scratch';run='a'*32;where=scratch/'native/runs'/run;where.mkdir(parents=True)
        (scratch/'native/latest-run.txt').write_text(run+'\n')
        guest=scratch/'guest';guest.mkdir();(guest/'manifest.json').write_text('{}');image=b'\0'*216
        data={'image':{'bytes':216,'sha256':q.common.hashlib.sha256(image).hexdigest()},'sources':{},'recipes':{},'tools':{}}
        built=folder/'bare.a';built.write_bytes(archive());sdk=where/'sdk/lib';sdk.mkdir(parents=True)
        (sdk/'libdreamblast_core.a').write_bytes(archive(b'1234567891  '));config=sdk/'cmake/Dreamblast/DreamblastConfig.cmake';config.parent.mkdir(parents=True);config.write_text('controlled package')
        ident={'core_build_id':IDENTITY,'core_build_id_before_build':IDENTITY,'image_bytes':216,'image_sha256':data['image']['sha256'],
            'old_guest_sha256':q.native.OLD_GUEST_SHA256,'manifest_sha256':q.sha(guest/'manifest.json'),'guest_sources':{},'guest_recipes':{},'guest_tools':{},
            'sdk_archive_sha256':q.sha(sdk/'libdreamblast_core.a'),'installed_package_sha256':q.sha(config)}
        for field,digest,inputs in (('host_source_files','host_source_sha256',q.native.HOST_INPUTS),('core_source_files','core_source_sha256',q.native.CORE_INPUTS)):
            ident[field]=q.native._source_hashes(inputs);ident[digest]=q.native._manifest_digest(ident[field]);ident[digest+'_after_build']=ident[digest]
        for target,key in (('dreamblast-interactive-host','host_executable_sha256'),('dreamblast-interactive-selftest','selftest_executable_sha256')):
            bundle=where/'host-build'/(target+'.app');executable=bundle/'Contents/MacOS'/target;executable.parent.mkdir(parents=True);executable.write_bytes(target.encode())
            resource=bundle/'Contents/Resources/guest.bin';resource.parent.mkdir();resource.write_bytes(image);ident[key]=q.sha(executable)
        stages=[dict(name=name,category='PASS',exit_code=0,duration_seconds=.01) for name in ('core_release_build','install_current_sdk','native_configure','native_build')]
        q.native._old_fixture(where,5,{'stages':stages})
        rows=[];factory=native_tests.NativeContract()
        for mode in ('positive','suppress-input','wrong-pixel','missing-output'):
            record=factory.record();record.update(run_id=run,mode=mode,build_id=IDENTITY,image_sha256=data['image']['sha256'],executable_sha256=ident['selftest_executable_sha256'])
            if mode!='positive':record.update(status='expected_failure',exit_code=1,reset_count=0,failures=[q.native.NEGATIVE_REASONS[mode]])
            if mode=='wrong-pixel':
                record.update(events=0,dispatched_events=0,preflight=[],window_key=False,application_active=False)
                record['observations']=record['observations'][:1];record['observations'][0].update(expected_pixel=0xf800,production_draw=False,passed=False)
                record['observations'][0]['pixel_samples']['tile_center']['expected_pixel']=0xf800
            elif mode=='suppress-input':
                record.update(events=1,dispatched_events=1,preflight=record['preflight'][:1],final_poll=2,final_sampled=0xffff)
                record['observations']=record['observations'][:2];item=record['observations'][1];item.update(sampled=0xffff,raw_pixel=0x07e0,provider_pixel=0x07e0,production_draw=False,passed=False)
                for point,sample in item['pixel_samples'].items():
                    if point.startswith('tile_'):sample.update(raw_pixel=0x07e0,provider_pixel=0x07e0,draw_rgba=[0.0,1.0,0.0,1.0])
            elif mode=='missing-output':
                record.update(events=0,dispatched_events=0,preflight=[],window_key=False,application_active=False,final_poll=2)
                record['observations']=[dict(name='missing_output',poll=2,sampled=0xffff,busy=0,has_image=False,stale_raw_readable=False)]
            relative=f'native/runs/{run}/native-{mode}.json';(scratch/relative).write_text(json.dumps(record))
            row=dict(name=mode,status=record['status'],report=relative,pid=123)
            if mode!='positive':row['expected_reason']=q.native.NEGATIVE_REASONS[mode]
            rows.append(row);stages.append(dict(name='native-'+mode,category='PASS',exit_code=0,duration_seconds=.01,pid=123,
                launched_executable_sha256=ident['selftest_executable_sha256'],app_declared_exit_code=record['exit_code']))
        smoke_path=f'native/runs/{run}/production_background_smoke.json'
        smoke=dict(run_id=run,pid=124,executable_sha256=ident['host_executable_sha256'],build_id=IDENTITY,api_revision=q.host.API_REVISION,fixture_sha256=data['image']['sha256'],fixture_mode='bundle_default',window_visible=1,window_key=0,application_active=0,
            interactive_guest=dict(has_progress=True,image_sha256=data['image']['sha256'],retired=4577,poll=4,busy=0,sampled=65535,raw_pixel_available=True,raw_pixel=2016))
        (scratch/smoke_path).write_text(json.dumps(smoke));stages.append(dict(name='production_background_smoke',category='PASS',exit_code=0,duration_seconds=.01,pid=124,launched_executable_sha256=ident['host_executable_sha256']))
        parent=dict(schema=1,status='passed',action='verify-controls',run_id=run,identity=ident,stages=stages,native_results=rows,
            durations_seconds={'total':1.0},limits={'child_timeout_seconds':60,'foreground_preflight_seconds':5,'output_bytes':262144},limitations=['Synthetic unit fixture; not execution evidence.'],
            production_smoke=dict(status='passed',report=smoke_path,pid=124),observations=['appkit_keydown','guest_completed_poll','raw_frame_pixel','provider_pixel','production_draw','appkit_keyup','reset_replay','suppressed_input_control','wrong_expected_pixel_control','missing_output_control'])
        (where/'report.json').write_text(json.dumps(parent));return scratch,where,data,{'identity':IDENTITY,'archive':built}
    def test_complete_native_bundle_and_cross_run_corruption(self):
        with tempfile.TemporaryDirectory(dir=ROOT) as folder:
            scratch,where,data,release=self.native_bundle(Path(folder))
            self.assertEqual(q.compiled_native(scratch,Path(folder),data,release)['archive_relationship'],'identical-except-BSD-symbol-index-timestamp')
            original=json.loads((where/'report.json').read_text())
            for kind in ('missing','duplicate','foreign_pid','foreign_executable','unavailable','unknown_schema','wrong_reason','stale_source','wrong_image','bad_duration','bad_stream_duration'):
                value=copy.deepcopy(original)
                if kind=='missing':value['native_results'].pop()
                elif kind=='duplicate':value['native_results'].append(copy.deepcopy(value['native_results'][0]))
                elif kind=='foreign_pid':value['native_results'][0]['pid']+=1
                elif kind=='foreign_executable':value['identity']['selftest_executable_sha256']='0'*64
                elif kind=='unavailable':value['native_results'][0]['status']='unavailable'
                elif kind=='unknown_schema':value['schema']=2
                elif kind=='wrong_reason':value['native_results'][1]['expected_reason']='unrelated'
                elif kind=='stale_source':value['identity']['host_source_files']={}
                elif kind=='wrong_image':value['identity']['image_sha256']='0'*64
                elif kind=='bad_duration':value['durations_seconds']=[]
                elif kind=='bad_stream_duration':value['stages'][0]['duration_seconds']=False
                (where/'report.json').write_text(json.dumps(value))
                with self.assertRaises(ValueError,msg=kind):q.compiled_native(scratch,Path(folder),data,release)
            (where/'report.json').write_text(json.dumps(original));self.assertTrue(q.compiled_native(scratch,Path(folder),data,release))

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--retained-tracer',action='store_true');args,remaining=parser.parse_known_args()
    if args.retained_tracer:
        result=subprocess.run([sys.executable,'-I',str(ROOT/'tools/qualify_compiled.py')],capture_output=True,text=True,timeout=60)
        assert result.returncode==1 and json.loads(result.stdout)['status']=='failed',result.stdout+result.stderr
        assert any(word in result.stdout for word in ('stale','missing','incomplete')),result.stdout
        print('PASS: actual retained-bundle CLI refuses stale evidence without semantic execution')
    unittest.main(argv=[sys.argv[0],*remaining],verbosity=2)
