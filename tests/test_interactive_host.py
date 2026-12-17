"""Portable native-evidence and owned-process controls; never activates an app."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import runpy
import signal
import sys
import tempfile
import time
import unittest
from unittest import mock

ROOT=Path(__file__).resolve().parent.parent
VERIFICATION=runpy.run_path(str(ROOT/'tools/verification.py'))
HEADER_REVISION=VERIFICATION['header_api_revision']()
HEADER_AT_SEVEN=(ROOT/'include/dreamblast/dreamblast.h').read_text().replace('DB_API_REVISION UINT32_C(%d)'%HEADER_REVISION,'DB_API_REVISION UINT32_C(%d)'%(HEADER_REVISION+1),1)
spec=importlib.util.spec_from_file_location('native_driver',ROOT/'tools/check_interactive_host.py')
driver=importlib.util.module_from_spec(spec);spec.loader.exec_module(driver)

class NativeContract(unittest.TestCase):
    def record(self):
        observations=[]
        for name,poll,sample,pixel,retired in (('neutral',1,0xffff,0x07e0,1173),
                ('pressed',2,0xfffb,0xf800,2307),('released',3,0xffff,0x07e0,3441),
                ('reset_replay',1,0xffff,0x07e0,1173)):
            points={}
            for point in ('tile_top_left','tile_bottom_right','tile_center','before_x','after_x','before_y','after_y'):
                color=pixel if point.startswith('tile_') else 0
                rgba=[0.0,1.0,0.0,1.0] if color==0x07e0 else [1.0,0.0,0.0,1.0] if color==0xf800 else [0.0,0.0,0.0,1.0]
                points[point]=dict(raw_pixel=color,provider_pixel=color,expected_pixel=color,
                    raw_available=True,provider_available=True,draw_rgba=rgba)
            observations.append(dict(name=name,poll=poll,sampled=sample,busy=0,retired=retired,pixel_samples=points,
                expected_sample=sample,raw_pixel=pixel,provider_pixel=pixel,expected_pixel=pixel,
                raw_available=True,provider_available=True,production_draw=True,passed=True))
        return dict(schema=1,exit_code=0,run_id='a'*32,pid=123,build_id='test-core',api_revision=driver.API_REVISION,
            image_sha256='b'*64,executable_sha256='c'*64,mode='positive',status='passed',
            window_visible=True,window_key=True,application_active=True,canvas_first_responder=True,
            events=2,dispatched_events=3,reset_count=1,
            preflight=[dict(event=name,visible=1,active=1,key=1,can_be_key=1,events_before=index,passed=True)
                for index,name in enumerate(('space-down','space-up','r-reset'))],
            observations=observations,failures=[],final_poll=1,final_sampled=0xffff,final_busy=0)
    def errors(self,value,mode='positive',reason=None):
        return driver.validate_native_report(value,mode=mode,run_id='a'*32,pid=123,
            build_id='test-core',image_sha256='b'*64,executable_sha256='c'*64,expected_failure=reason)
    def test_complete_positive_and_strict_inventory(self):
        self.assertEqual(self.errors(self.record()),[])
        for key in self.record():
            value=self.record();del value[key]
            self.assertTrue(self.errors(value),key)
        value=self.record();value['extra']=True;self.assertTrue(self.errors(value))
        for replacement in ([],self.record()['observations'][:3],self.record()['observations']*2):
            value=self.record();value['observations']=replacement
            self.assertTrue(self.errors(value))
    def test_native_marker_and_parent_links_leave_outside_untouched(self):
        with tempfile.TemporaryDirectory(dir=ROOT) as workspace, tempfile.TemporaryDirectory(prefix='build-native-outside-',dir=ROOT) as outside:
            workspace=Path(workspace);outside=Path(outside);victim=outside/'latest-run.txt'
            victim.write_text('outside sentinel')
            (workspace/'native').symlink_to(outside,target_is_directory=True)
            with self.assertRaises(driver.DriverError):driver.native_runs(workspace)
            self.assertEqual(victim.read_text(),'outside sentinel')
            (workspace/'native').unlink();driver.native_runs(workspace)
            marker=workspace/'native/latest-run.txt'
            for hardlink in (False,True):
                if hardlink:os.link(victim,marker)
                else:marker.symlink_to(victim)
                try:
                    with self.assertRaises((driver.DriverError,ValueError)):
                        driver.write_latest(workspace,'a'*32)
                    self.assertEqual(victim.read_text(),'outside sentinel')
                finally:marker.unlink()
            driver.write_latest(workspace,'a'*32)
            self.assertEqual(marker.read_text(),'a'*32+'\n')
    def test_fresh_record_follows_the_header_revision(self):
        self.assertEqual(driver.API_REVISION,HEADER_REVISION)
        stale=self.record();seven=self.record();seven['api_revision']=HEADER_REVISION+1
        with mock.patch.object(driver,'API_REVISION',VERIFICATION['header_api_revision'](HEADER_AT_SEVEN)):
            self.assertEqual(self.errors(seven),[])
            self.assertTrue(any('API revision' in item for item in self.errors(stale)))
    def test_stale_foreign_skipped_and_wrong_semantics(self):
        for key,replacement in (('run_id','d'*32),('pid',124),('build_id','stale'),
                ('image_sha256','d'*64),('executable_sha256','e'*64),('status','skipped'),
                ('events',True),('exit_code',True),('api_revision',True),('preflight',[])):
            value=self.record();value[key]=replacement;self.assertTrue(self.errors(value),key)
        for key in ('poll','sampled','busy','retired','expected_sample','raw_pixel','provider_pixel','expected_pixel'):
            value=self.record();value['observations'][0][key]=True
            self.assertTrue(self.errors(value),key)
        for key,replacement in (('raw_pixel',0),('provider_pixel',0),('production_draw',False),('passed',False)):
            value=self.record();value['observations'][1][key]=replacement;self.assertTrue(self.errors(value),key)
        value=self.record();value['observations'][1]['poll']=1;self.assertTrue(self.errors(value))
        value=self.record();value['observations'][3]['retired']+=1;self.assertTrue(self.errors(value))
        value=self.record();value['observations'][3]['poll']=2;value['final_poll']=2
        self.assertTrue(self.errors(value),'reset must replay the initial guest poll')
    def test_exact_wrong_pixel_failure_and_no_key_controls(self):
        value=self.record();value.update(mode='wrong-pixel',status='expected_failure',exit_code=1,events=0,
            dispatched_events=0,reset_count=0,preflight=[],failures=['WRONG_EXPECTED_PIXEL'],
            window_key=False,application_active=False)
        value['observations']=value['observations'][:1]
        value['observations'][0].update(expected_pixel=0xf800,production_draw=False,passed=False)
        value['observations'][0]['pixel_samples']['tile_center']['expected_pixel']=0xf800
        self.assertEqual(self.errors(value,'wrong-pixel','WRONG_EXPECTED_PIXEL'),[])
        for key,replacement in (('failures',['UNRELATED_FAILURE']),('status','passed'),('exit_code',0)):
            bad=copy.deepcopy(value);bad[key]=replacement
            self.assertTrue(self.errors(bad,'wrong-pixel','WRONG_EXPECTED_PIXEL'))
        bad=copy.deepcopy(value);bad['observations'][0]['raw_pixel']=0
        self.assertTrue(self.errors(bad,'wrong-pixel','WRONG_EXPECTED_PIXEL'))
    def test_edges_background_orientation_and_actual_draw_are_required(self):
        for point in self.record()['observations'][0]['pixel_samples']:
            value=self.record();del value['observations'][0]['pixel_samples'][point]
            self.assertTrue(self.errors(value),point)
            value=self.record();value['observations'][0]['pixel_samples'][point]['raw_pixel']^=1
            self.assertTrue(self.errors(value),point)
        value=self.record();value['observations'][0]['pixel_samples']['before_y']['draw_rgba']=[0.0,1.0,0.0,1.0]
        self.assertTrue(self.errors(value),'guest background must draw black')
        value=self.record();value['observations'][1]['pixel_samples']['tile_top_left']['draw_rgba']=[0.0,1.0,0.0,1.0]
        self.assertTrue(self.errors(value),'red source must draw red')
    def test_suppressed_key_must_show_fresh_neutral_guest_response(self):
        value=self.record();value.update(mode='suppress-input',status='expected_failure',exit_code=1,events=1,
            dispatched_events=1,reset_count=0,preflight=value['preflight'][:1],
            failures=['SUPPRESSED_INPUT'],final_poll=2,final_sampled=0xffff)
        value['observations']=value['observations'][:2]
        item=value['observations'][1]
        item.update(sampled=0xffff,raw_pixel=0x07e0,provider_pixel=0x07e0,
            production_draw=False,passed=False)
        for point,sample in item['pixel_samples'].items():
            if point.startswith('tile_'):
                sample.update(raw_pixel=0x07e0,provider_pixel=0x07e0,draw_rgba=[0.0,1.0,0.0,1.0])
        self.assertEqual(self.errors(value,'suppress-input','SUPPRESSED_INPUT'),[])
        bad=copy.deepcopy(value);bad['observations'][1]['sampled']=0xfffb
        self.assertTrue(self.errors(bad,'suppress-input','SUPPRESSED_INPUT'))
        bad=copy.deepcopy(value);bad['observations'][1]['raw_available']=False
        self.assertTrue(self.errors(bad,'suppress-input','SUPPRESSED_INPUT'))
    def test_missing_output_clears_stale_pixels(self):
        value=self.record();value.update(mode='missing-output',status='expected_failure',exit_code=1,events=0,
            dispatched_events=0,reset_count=0,preflight=[],failures=['MISSING_OUTPUT'],
            window_key=False,application_active=False)
        value['final_poll']=2
        value['observations']=[dict(name='missing_output',poll=2,sampled=0xffff,busy=0,
            has_image=False,stale_raw_readable=False)]
        self.assertEqual(self.errors(value,'missing-output','MISSING_OUTPUT'),[])
        for key in ('has_image','stale_raw_readable'):
            bad=copy.deepcopy(value);bad['observations'][0][key]=True
            self.assertTrue(self.errors(bad,'missing-output','MISSING_OUTPUT'))
    def test_unavailable_does_not_qualify_a_positive(self):
        value=self.record();value.update(status='unavailable',exit_code=77,events=0,dispatched_events=0,
            window_key=False,application_active=False)
        self.assertTrue(self.errors(value),'unavailable must not be a positive validation pass')
    def child(self,source,timeout=.25):
        with tempfile.TemporaryDirectory(prefix='build-native-child-',dir=ROOT) as folder:
            folder=Path(folder);script=folder/'child';script.write_text('#!'+sys.executable+'\n'+source)
            script.chmod(0o700);report={'stages':[]}
            try:
                with mock.patch.object(driver,'_process_image_path',return_value=script.resolve()):
                    with self.assertRaises(driver.DriverError) as error:
                        driver._run_native('probe',script,folder,'a'*32,'positive',timeout,
                            {'executable_sha256':driver.common.sha(script),'image_sha256':'b'*64},'test-core',report)
                return error.exception.category,report,folder
            finally:
                for stage in report['stages']:
                    try:os.killpg(stage['pid'],signal.SIGKILL)
                    except ProcessLookupError:pass
    def test_successful_empty_process_is_missing_output(self):
        category,_,_=self.child('pass\n',1)
        self.assertEqual(category,'MISSING_OUTPUT')
    def test_output_bound_is_a_real_child_failure(self):
        category,_,_=self.child('import os,time\nos.write(1,b"x"*1048576)\ntime.sleep(2)\n',1)
        self.assertEqual(category,'OUTPUT_LIMIT')
    def test_timeout_reaps_owned_descendant_after_leader_exit(self):
        with tempfile.TemporaryDirectory(prefix='build-native-owned-',dir=ROOT) as folder:
            folder=Path(folder);beat=folder/'heartbeat';script=folder/'leader'
            descendant='import signal,time;from pathlib import Path;signal.signal(signal.SIGTERM,signal.SIG_IGN);p=Path('+repr(str(beat))+');exec("while True:\\n p.write_text(str(time.time()));time.sleep(.03)")'
            script.write_text('#!'+sys.executable+'\nimport subprocess,sys\nsubprocess.Popen([sys.executable,"-c",'+repr(descendant)+'])\n')
            script.chmod(0o700);report={'stages':[]}
            try:
                with mock.patch.object(driver,'_process_image_path',return_value=script.resolve()):
                    with self.assertRaises(driver.DriverError) as error:
                        driver._run_native('timeout-probe',script,folder,'a'*32,'positive',1.5,
                            {'executable_sha256':driver.common.sha(script),'image_sha256':'b'*64},'test-core',report)
                self.assertEqual(error.exception.category,'TIMEOUT')
                self.assertTrue(beat.is_file());last=beat.read_bytes();time.sleep(.2)
                self.assertEqual(last,beat.read_bytes(),'owned descendant survived leader exit and timeout')
            finally:
                for stage in report['stages']:
                    try:os.killpg(stage['pid'],signal.SIGKILL)
                    except ProcessLookupError:pass

if __name__=='__main__':unittest.main(verbosity=2)
