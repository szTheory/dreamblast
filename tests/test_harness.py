"""Real core journeys plus explicit host doubles and false-green evidence samples."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import runpy
import signal
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from unittest import mock
if not __debug__:
    raise RuntimeError('Assertions must be enabled')
root = Path(__file__).resolve().parent.parent
helpers = runpy.run_path(str(root / 'tools/verification.py'))
harness = runpy.run_path(str(root / 'tools/diagnostic_harness.py'))
runner = Path(sys.argv[1]).resolve()
identity = Path(sys.argv[2]).read_text().strip()
original = bytes.fromhex('14e116e213632c3332200900')
for name,payload,expected,budget,outcome,pc in [
    ('real-pass',original,42,6,'passed',None),
    ('real-wrong-expectation',original,43,6,'semantic-mismatch',None),
    ('real-changed-guest',original[:2]+b'\x17'+original[3:],42,6,'semantic-mismatch',None),
    ('real-before-store',original,42,4,'missing-output',None),
    ('real-bounded-loop',bytes.fromhex('feaf0900'),42,100,'no-progress',0x8c010000),
    ('real-FPU-fault',bytes.fromhex('00f0'),42,1,'guest-fault',None),
    ('real-malformed-image',b'\x09',42,6,'refused',None)]:
    verdict = harness['run_fixture'](runner,payload,expected,budget,identity,no_progress_pc=pc)
    assert verdict['outcome']==outcome,(name,verdict)
    print('CONTROL '+name+': '+outcome+' sha256='+verdict['fixture_sha256'])

# These children are HOST DOUBLES, not emulation or hardware evidence.
def child(code, expected='harness-error', detail=None, timeout=5.0):
    verdict = helpers['evaluate']([sys.executable,'-I','-c',code],42,6,identity,timeout)
    assert verdict['outcome']==expected,verdict
    if detail is not None: assert verdict['detail']==detail,verdict
child('import time; time.sleep(1)', 'timeout', 'host-deadline', 0.05)
child('pass','missing-output','missing-record')
child('raise SystemExit(17)')
child("print('not-json')")
child("import os; os.write(1,b'x'*65537)",detail='output-limit')
child("import os; os.write(1,b'x'*40000); os.write(2,b'y'*40000)",detail='output-limit')
# Darwin answers EPERM for a group holding only exited, unreaped children. One
# such answer must not replace the verdict; a lasting one must not look like a kill.
real_killpg=os.killpg
answers=[]
def zombie_then_real(pgid,sig):
    answers.append(sig)
    if len(answers)==1: raise PermissionError(1,'Operation not permitted')
    real_killpg(pgid,sig)
with mock.patch.object(os,'killpg',zombie_then_real):
    child("import os; os.write(1,b'x'*65537)",detail='output-limit')
assert len(answers)>=2,answers
sleeper=subprocess.Popen([sys.executable,'-I','-c','import time; time.sleep(30)'],start_new_session=True)
try:
    with mock.patch.object(os,'killpg',side_effect=PermissionError(1,'Operation not permitted')):
        try: helpers['kill_owned_group'](sleeper,0.05)
        except PermissionError: pass
        else: raise AssertionError('an unsignalable live group was reported as killed')
finally:
    sleeper.kill(); sleeper.wait()
# The host and guest drivers own groups too: each must keep its own verdict when
# the first signal of each kind is answered with EPERM.
def driver(name):
    spec=importlib.util.spec_from_file_location('eperm_'+name,root/'tools'/(name+'.py'))
    module=importlib.util.module_from_spec(spec); sys.modules[spec.name]=module
    spec.loader.exec_module(module)
    return module
def zombie_control(name,action):
    refused=[]
    def once(pgid,sig):
        if sig not in refused:
            refused.append(sig); raise PermissionError(1,'Operation not permitted')
        real_killpg(pgid,sig)
    with mock.patch.object(os,'killpg',once):
        action()
    assert refused,name
    print('CONTROL zombie-group '+name+': verdict kept')
def owned_sleeper():
    return subprocess.Popen([sys.executable,'-I','-c','import time; time.sleep(30)'],start_new_session=True)
def killed(sleeper,action):
    try:
        action(); assert sleeper.wait(timeout=5)==-signal.SIGKILL
    finally:
        sleeper.kill(); sleeper.wait()
flood="import os,time; os.write(1,b'x'*2097152); time.sleep(30)"
check_host=driver('check_host')
check_host.RUN.update(durations_seconds={},stages=[])
def bounded_command():
    try: check_host.run_command('eperm',[sys.executable,'-I','-c',flood],root,10,'UNUSED',output_limit=16)
    except check_host.CheckFailure as error: assert error.category=='OUTPUT_LIMIT',error.category
    else: raise AssertionError('output bound was not refused')
zombie_control('check_host.run_command',bounded_command)
sleeper=owned_sleeper()
zombie_control('check_host.cleanup_launched_application',lambda: killed(sleeper,
    lambda: check_host.cleanup_launched_application(sleeper,root/'no-such-application',None)))
sleeper=owned_sleeper(); image=Path(sys.executable).resolve()
with mock.patch.object(check_host,'process_image_path',lambda pid: image):
    zombie_control('check_host.stop_owned_application',lambda: killed(sleeper,
        lambda: check_host.stop_owned_application(sleeper.pid,image)))
paced_host=driver('check_paced_host')
def bounded_launch():
    stage=paced_host._launch_direct('eperm',Path(sys.executable),['-I','-c','import time; time.sleep(30)'],0.5,background=True)
    assert stage['category']=='TIMEOUT',stage
zombie_control('check_paced_host._launch_direct',bounded_launch)
artifact=driver('compiled_artifact')
def bounded_execute():
    try: artifact.execute([sys.executable,'-I','-c',flood],10)
    except artifact.Refusal as error: assert 'output bound' in str(error),error
    else: raise AssertionError('output bound was not refused')
zombie_control('compiled_artifact.execute',bounded_execute)
guest=driver('compiled_guest')
with tempfile.TemporaryDirectory(prefix='build-eperm-',dir=root) as temporary:
    scratch=Path(temporary); (scratch/'logs').mkdir()
    state={'root':scratch,'deadline_epoch':float('inf'),'result_path':scratch/'result.json',
        'result':{'host':{},'stages':[]}}
    def stopped_child():
        with mock.patch.object(guest,'check_budget',lambda state: None), \
             mock.patch.object(guest,'check_deadline',side_effect=guest.Stop('control stop')):
            try: guest.run_child('eperm',[sys.executable,'-I','-c','import time; time.sleep(30)'],scratch,state,os.environ.copy())
            except guest.Stop as error: assert str(error)=='control stop',error
            else: raise AssertionError('stop was not raised')
    zombie_control('compiled_guest.run_child',stopped_child)
verdict=helpers['evaluate'](['/nonexistent-dreamblast-runner'],42,6,identity)
assert verdict['outcome']=='harness-error'
record={'schema':1,'status':'match','profile':'dreamcast-direct-load-diagnostic','api_revision':helpers['header_api_revision'](),'build_identity':identity,
        'work_unit':'retired-instruction','requested':6,'retired':6,'cumulative_retired':6,'mailbox':42,'expected':42,
        'expected_source':'host-argument','fixture':'host-double.bin','pc':0x8c01000c,'r3':42,'fault_address':0,
        'opcode':9,'pending_branch':0,'branch_target':0,'stop':0}
for field,value in [('build_identity','foreign'),('profile','foreign-profile'),('mailbox',43),('retired',7),('retired',True),('status','mismatch')]:
    wrong=copy.deepcopy(record);wrong[field]=value
    verdict=helpers['classify'](0,json.dumps(wrong),'',42,6,identity)
    assert verdict['outcome']=='harness-error',(field,verdict)
planted=helpers['header_api_revision']()+1
seven_header=(root/'include/dreamblast/dreamblast.h').read_text().replace('DB_API_REVISION UINT32_C(%d)'%helpers['header_api_revision'](),'DB_API_REVISION UINT32_C(%d)'%planted,1)
expected7=helpers['header_api_revision'](seven_header)
assert expected7==planted
fresh7=dict(record,api_revision=planted)
verdict=helpers['classify'](0,json.dumps(fresh7),'',42,6,identity,revision=expected7)
assert verdict['outcome']=='passed',verdict
verdict=helpers['classify'](0,json.dumps(record),'',42,6,identity,revision=expected7)
assert verdict['outcome']=='harness-error' and 'invalid-record' in verdict['detail'],verdict
try: helpers['header_api_revision'](seven_header+seven_header[seven_header.index('#define DB_API_REVISION'):][:60])
except ValueError: pass
else: raise RuntimeError('A duplicate revision definition was accepted')
try: helpers['header_api_revision']('')
except ValueError: pass
else: raise RuntimeError('A missing revision definition was accepted')
for revision in (5,4,3,True):
    wrong=copy.deepcopy(record);wrong['api_revision']=revision
    verdict=helpers['classify'](0,json.dumps(wrong),'',42,6,identity)
    assert verdict['outcome']=='harness-error' and 'invalid-record' in verdict['detail'],verdict
for text in [json.dumps(record)+'\n'+json.dumps(record),json.dumps(record)[:-1]+',"mailbox":42}', '{"schema":NaN}']:
    assert helpers['classify'](0,text,'',42,6,identity)['outcome']=='harness-error'

inventory={'tests':[{'name':'sample','properties':[]}]}
assert helpers['validate_inventory'](inventory,['sample'])==['sample']
for wrong in [{'tests':[]},{'tests':[{'name':'other'}]}, {'tests':[{'name':'sample','properties':[{'name':'DISABLED','value':True}]}]}, {'tests':[{'name':'sample'},{'name':'sample'}]}]:
    try: helpers['validate_inventory'](wrong,['sample'])
    except (ValueError,KeyError,TypeError): pass
    else: raise RuntimeError('False-green inventory accepted')
with tempfile.TemporaryDirectory() as temp:
    xml=Path(temp)/'report.xml'
    valid='<testsuite tests="1" failures="0"><testcase name="sample" status="run" time="0.1"/></testsuite>'
    xml.write_text(valid)
    assert helpers['validate_junit'](xml,['sample'])=={'sample':0.1}
    for invalid in [valid.replace('status="run"','status="notrun"'),valid.replace('/>','><skipped/></testcase>'),valid.replace('/>','><failure/></testcase>'),valid.replace('/>','><error/></testcase>'),'<testsuite tests="0"/>',valid.replace('sample','other'),'<invalid']:
        xml.write_text(invalid)
        try: helpers['validate_junit'](xml,['sample'])
        except (ValueError,KeyError,TypeError,ET.ParseError):
            pass
        else: raise RuntimeError('False-green execution record accepted')
    xml.write_text(valid)
    helpers['prepare_junit'](xml)
    assert not xml.exists(), 'stale executed record survived preparation'
    try: helpers['validate_junit'](xml,['sample'])
    except FileNotFoundError: pass
    else: raise RuntimeError('False-green missing fresh execution report accepted')
    xml.write_text('<testsuite tests="2"><testcase name="sample" status="run" time="0"/><testcase name="sample" status="run" time="0"/></testsuite>')
    try: helpers['validate_junit'](xml,['sample','second'])
    except ValueError: pass
    else: raise RuntimeError('Duplicate JUnit case accepted')
assert helpers['evaluate']([str(runner)],42,1000001,identity)['outcome']=='refused'
driver=runpy.run_path(str(root/'tools/check.py'))
with tempfile.TemporaryDirectory() as directory:
    build=Path(directory)
    (build/'CMakeCache.txt').write_text('CMAKE_BUILD_TYPE:STRING=Release\nDREAMBLAST_TIER:STRING=full\n')
    (build/'identity-Release.txt').write_text('controlled-identity')
    (build/'targets-Release.json').write_text(json.dumps({name:str(runner) for name in ('benchmark','runner','archive','elf_archive')}))
    def controlled_stage(command,**kwargs):
        return subprocess.CompletedProcess(command,0,'[]' if command[0]=='ctest' else '', '')
    with mock.patch.dict(os.environ,{'DREAMBLAST_BUILD_DIR':str(build),'DREAMBLAST_CONFIG':'Release'}), mock.patch.object(subprocess,'run',side_effect=controlled_stage):
        assert driver['main']([])==1
    failure=json.loads((build/'evidence/check.json').read_text())
    assert failure['outcome']=='failed' and failure['failure_stage']=='inventory'

# The canonical check end to end on synthetic stages: commands, guest tools and test output are host doubles, while the
# policy, the control ledger and every validator that makes the evidence mandatory are the real ones. Each variant
# damages one thing and the check must refuse it at the stage and for the reason that names that thing.
from xml.sax.saxutils import escape
policy=helpers['validate_policy'](json.loads((root/'tests/required-suites.json').read_text()))
ledger=json.loads((root/'tests/required-controls.json').read_text())
real_run_path=runpy.run_path
CUSTOM='set(CTEST_CUSTOM_MAXIMUM_PASSED_TEST_OUTPUT_SIZE 262144)\nset(CTEST_CUSTOM_MAXIMUM_FAILED_TEST_OUTPUT_SIZE 262144)\n'
GUEST_ROOTS=('compiled','interactive','paced','float')
COMPILED_CASES=('installed','relocated','installed-wrong-pixel','installed-unsupported','relocated-wrong-pixel','relocated-unsupported',
                'stale_metadata','foreign_archive','missing_artifact','missing_output','timeout','harness_error')
INTERACTIVE_CASES=('installed','relocated','installed-wrong-pixel','relocated-wrong-pixel','installed-unsupported','relocated-unsupported')
PACED_CASES=tuple(lane+suffix for lane in ('installed','relocated') for suffix in ('','-wrong-pixel','-unsupported','-no-tick'))
paced_module=real_run_path(str(root/'tools/paced_guest.py'))
float_module=real_run_path(str(root/'tools/float_guest.py'))
FLOAT_BYTES=64
CONTROL_EXIT={'wrong-pixel':77,'unsupported':75,'no-tick':74}
CONTROL_REASON={'wrong-pixel':'semantic_mismatch','unsupported':'unsupported_instruction','no-tick':paced_module['NO_TICK_PREFIX']}
canonical_tools=lambda name:str(root/'tools'/name)

def float_cases_for(identity):
    """The 24 retained float cases with the contract's exit codes and reason words, in the recorded shapes."""
    cases=[]
    for lane in ('installed','relocated'):
        journey={'schema':1,'status':'passed','image_bytes':FLOAT_BYTES,'core_identity':identity,'observations':float_module['OBSERVATIONS'],'retired':float_module['EXPECTED_RETIRED']}
        cases.append({'name':lane,'status':'passed','core_identity':identity,'exit_code':0,'stdout':json.dumps(journey),'stderr':'','report':journey})
        for mode,(observation,floor) in float_module['DETERMINISM'].items():
            value={'schema':1,'status':'passed','mode':mode,'image_bytes':FLOAT_BYTES,'core_identity':identity,'observations':[observation],'checks':floor}
            cases.append({'name':lane+'-'+mode,'status':'passed','exit_code':0,'report':value})
        for mode,code,reason,_ in float_module['CONTROLS']:
            cases.append({'name':lane+'-'+mode,'status':'expected_failure','exit_code':code,'stderr':reason+': synthetic'})
    return cases

def controlled_check(tier,*,drop_line=None,custom=True,omit_paced=False,paced_exit=None,paced_cases=PACED_CASES,guard=(),float_edit=None,omit_float=False,tests_timeout=None):
    """Runs check.main on a synthetic build directory and returns (exit code, check.json, guest tools asked for).
    The caller's tests wall bound variable is removed unless the case sets one through tests_timeout, so the run never inherits it."""
    names=helpers['select_tier'](policy,tier)
    asked=[]
    invocations=[]
    timeouts=[]
    with tempfile.TemporaryDirectory(prefix='dreamblast-check-wiring-') as directory:
        top=Path(directory)
        build=top/'build'
        (build/'evidence').mkdir(parents=True)
        for name in ('benchmark','runner','archive','elf_archive'):
            (top/(name+'.bin')).write_bytes(name.encode())
        (build/'targets-Release.json').write_text(json.dumps({name:str(top/(name+'.bin')) for name in ('benchmark','runner','archive','elf_archive')}))
        (build/'identity-Release.txt').write_text('controlled-identity')
        if custom: (build/'CTestCustom.cmake').write_text(CUSTOM)
        cache=['CMAKE_BUILD_TYPE:STRING=Release','DREAMBLAST_TIER:STRING='+tier]
        for kind,key in (('compiled','COMPILED'),('interactive','INTERACTIVE'),('paced','PACED'),('float','FLOAT')):
            (top/kind/'guest').mkdir(parents=True)
            (top/kind/'guest/manifest.json').write_text('{"manifest":"'+kind+'"}')
            (top/kind/'guest/guest.bin').write_bytes(kind.encode()*8)
            cache.append('DREAMBLAST_%s_MANIFEST:FILEPATH=%s'%(key,top/kind/'guest/manifest.json'))
        (build/'CMakeCache.txt').write_text('\n'.join(cache)+'\n')
        sha=lambda path:__import__('hashlib').sha256(Path(path).read_bytes()).hexdigest()

        def tool(name):
            module=dict(real_run_path(canonical_tools(name)))
            kind=name.split('_')[0]
            asked.append(kind)
            if kind=='compiled':
                module['workspace']=lambda value:Path(value)
                module['admit']=lambda guest_root,manifest,timeout=30:{'image':{'sha256':sha(guest_root/'guest/guest.bin'),'bytes':64}}
            else:
                module['workspace']=lambda value:Path(value)
                module['admit']=lambda guest_root,toolchain,manifest=None,selected=None,timeout=60:{
                    'image':{'sha256':sha(guest_root/'guest/guest.bin'),'bytes':64}}
                if kind!='float': module['validate_report']=lambda result,image_bytes,identity:None
            return module

        def stand_in(path,*arguments,**keywords):
            name=Path(path).name
            if name in ('compiled_artifact.py','interactive_guest.py','paced_guest.py','float_guest.py'):
                assert name not in guard,'a portable check asked for guest admission: '+name
                return tool(name)
            return real_run_path(path,*arguments,**keywords)

        def case(name,identity,exit_codes,reasons):
            if name in ('installed','relocated'):
                return {'name':name,'status':'passed','core_identity':identity,'exit_code':0,'stdout':'','stderr':''}
            control=name.split('-',1)[1] if '-' in name else name
            return {'name':name,'status':'expected_failure','exit_code':exit_codes.get(control,1),'stdout':'',
                    'stderr':reasons.get(control,'harness_error: synthetic')+': synthetic'}

        def write_records(identity):
            for kind,cases,codes,reasons in (('compiled',COMPILED_CASES,{},{}),
                    ('interactive',INTERACTIVE_CASES,{'wrong-pixel':77,'unsupported':75},CONTROL_REASON),
                    ('paced',paced_cases,paced_exit or CONTROL_EXIT,CONTROL_REASON),
                    ('float',(),{},{})):
                if kind=='paced' and omit_paced: continue
                record={'status':'passed','manifest_sha256':sha(top/kind/'guest/manifest.json'),
                        'image_sha256':sha(top/kind/'guest/guest.bin'),
                        'cases':[case(name,identity,codes,reasons) for name in cases]}
                if kind=='float':
                    if omit_float: continue
                    record['cases']=float_cases_for(identity)
                    if float_edit is not None: float_edit(record)
                (top/kind/(kind+'-controls.json')).write_text(json.dumps(record))

        def controlled_run(command,**keywords):
            kind='configure' if command[0]=='cmake' and '-S' in command else 'build' if command[0]=='cmake' else 'inventory' if '--show-only=json-v1' in command else 'tests'
            timeouts.append((kind,keywords.get('timeout')))
            if command[0]=='cmake':
                return subprocess.CompletedProcess(command,0,'','')
            assert command[0]=='ctest',command
            if '--show-only=json-v1' in command:
                return subprocess.CompletedProcess(command,0,json.dumps({'tests':[{'name':name,'properties':[]} for name in names]}),'')
            cases=''
            selected=names
            if '-R' in command:
                pattern=__import__('re').compile(command[command.index('-R')+1])
                selected=[name for name in names if pattern.search(name)]
                invocations.append(selected)
            for name in selected:
                lines=[entry['line'] for entry in ledger['entries'] if entry['suite']==name and tier in entry['tiers']]
                if drop_line is not None and name==drop_line[0]: lines=[line for line in lines if line!=drop_line[1]]
                cases+='<testcase name="%s" status="run" time="0.01"><system-out>%s</system-out></testcase>'%(name,escape('\n'.join(lines)+'\nok\n'))
            Path(command[command.index('--output-junit')+1]).write_text(
                '<testsuite tests="%d" failures="0" errors="0" disabled="0" skipped="0">%s</testsuite>'%(len(selected),cases))
            if tier=='full': write_records('controlled-identity')
            return subprocess.CompletedProcess(command,0,'','')

        flags=['-DDREAMBLAST_TIER=portable'] if tier=='portable' else []
        with mock.patch.dict(os.environ,{'DREAMBLAST_BUILD_DIR':str(build),'DREAMBLAST_CONFIG':'Release'}), \
                mock.patch.object(subprocess,'run',side_effect=controlled_run), mock.patch.object(runpy,'run_path',stand_in), \
                mock.patch.object(sys,'stdout',new=open(os.devnull,'w')), mock.patch.object(sys,'stderr',new=open(os.devnull,'w')):
            os.environ.pop('DREAMBLAST_TESTS_TIMEOUT_SECONDS',None)
            if tests_timeout is not None: os.environ['DREAMBLAST_TESTS_TIMEOUT_SECONDS']=tests_timeout
            code=driver['main'](flags)
        report=json.loads((build/'evidence/check.json').read_text())
        controlled_check.last_invocations=invocations
        controlled_check.last_timeouts=timeouts
        return code,report,asked

def refused_at(label,stage,fragment,*arguments,**keywords):
    code,report,_=controlled_check(*arguments,**keywords)
    assert code==1 and report['outcome']=='failed' and report['failure_stage']==stage and fragment in report['error'],(label,code,report.get('failure_stage'),report.get('error'))
    print('CONTROL check-wiring '+label+' refused at '+stage+': '+report['error'][:80])

# Positive shapes first: both tiers pass with exactly their own evidence, so every refusal below has one cause.
code,report,asked=controlled_check('portable',guard=('compiled_artifact.py','interactive_guest.py','paced_guest.py','float_guest.py'))
applied=sum(1 for entry in ledger['entries'] if 'portable' in entry['tiers'])
assert code==0 and report['outcome']=='passed' and report['tier']=='portable' and asked==[],(code,report.get('error'))
assert report['controls']=={'ledger_sha256':__import__('hashlib').sha256((root/'tests/required-controls.json').read_bytes()).hexdigest(),
                            'entries':applied,'tier':'portable'},report['controls']
assert not any(key in report for key in ('compiled_guest','interactive_guest','paced_guest','float_guest')) and report['executed']==policy['portable']
code,report,asked=controlled_check('full')
assert code==0 and report['outcome']=='passed' and report['tier']=='full' and sorted(set(asked))==['compiled','float','interactive','paced'],(code,report.get('error'),asked)
assert report['controls']['entries']==len(ledger['entries']) and report['controls']['tier']=='full'
assert [set(group) for group in controlled_check.last_invocations]==[set(policy['portable']),set(policy['local_toolchain'])],'the full tier must run the portable suites first, then the local-toolchain suites'
assert set(report['suite_order'][:len(policy['portable'])])==set(policy['portable']) and set(report['suite_order'][len(policy['portable']):])==set(policy['local_toolchain']) and [row['name'] for row in report['costs']['slowest']]==sorted(policy['required'])[:5]
assert [stage['name'] for stage in report['stages'] if stage['name'].startswith('tests')]==['tests-portable','tests-local']
assert sorted(report['paced_guest'])==['controls_sha256','image_sha256','manifest_sha256','observations'] and report['paced_guest']['observations']==sorted(PACED_CASES)
assert all(key in report for key in ('compiled_guest','interactive_guest','paced_guest','float_guest')) and report['executed']==policy['required']
assert sorted(report['float_guest'])==['controls_sha256','image_sha256','manifest_sha256','observations'] and len(report['float_guest']['observations'])==24
assert report['float_guest']['observations']==sorted(case['name'] for case in float_cases_for('controlled-identity'))
# The test stages carry one bounded, recorded wall bound; every other stage keeps the same default. The host default is 240 s.
assert report['tests_timeout_seconds']==240 and all(value==240 for _,value in controlled_check.last_timeouts),controlled_check.last_timeouts
assert {kind for kind,_ in controlled_check.last_timeouts}=={'configure','build','inventory','tests'}
code,raised,_=controlled_check('full',tests_timeout='600')
assert code==0 and raised['tests_timeout_seconds']==600,(code,raised.get('error'))
assert sorted(set(controlled_check.last_timeouts))==[('build',240),('configure',240),('inventory',240),('tests',600)],controlled_check.last_timeouts
assert [stage['name'] for stage in raised['stages'] if stage['name'].startswith('tests')]==['tests-portable','tests-local']
for bad in ('90','239','901','6e2',''):
    refused_at('tests-timeout-environment-'+(bad or 'empty'),'tests_timeout','must be whole seconds from 240 to 900','portable',guard=('compiled_artifact.py','interactive_guest.py','paced_guest.py','float_guest.py'),tests_timeout=bad)
# Hermetic default: a caller that exports a larger bound (the Linux container does) must not change the default-bound result.
with mock.patch.dict(os.environ,{'DREAMBLAST_TESTS_TIMEOUT_SECONDS':'600'}):
    code,inherited,_=controlled_check('full')
    assert os.environ['DREAMBLAST_TESTS_TIMEOUT_SECONDS']=='600'
assert code==0 and inherited['tests_timeout_seconds']==240 and all(value==240 for _,value in controlled_check.last_timeouts),controlled_check.last_timeouts
# Each damaged variant is refused where it is damaged: the ledger is consulted, the output cap is required, the paced evidence is
# required with its three exit codes and eight cases, and the tier validator runs on the finished report.
line=next(entry for entry in ledger['entries'] if entry['suite']=='system_state')['line']
refused_at('missing-ledger-line-portable','controls','occurs 0 times','portable',drop_line=('system_state',line),guard=('compiled_artifact.py','interactive_guest.py','paced_guest.py','float_guest.py'))
refused_at('missing-ledger-line-full','controls','occurs 0 times','full',drop_line=('system_state',line))
paced_only=next(entry for entry in ledger['entries'] if entry['suite']=='paced_guest_contract')['line']
refused_at('missing-full-only-line','controls','occurs 0 times','full',drop_line=('paced_guest_contract',paced_only))
refused_at('output-cap-absent','controls','would be truncated','portable',custom=False,guard=('compiled_artifact.py','interactive_guest.py','paced_guest.py','float_guest.py'))
refused_at('paced-record-absent','paced_evidence','missing_artifact','full',omit_paced=True)
refused_at('paced-no-tick-exit-code','paced_evidence','paced control lacks semantic reason','full',paced_exit={**CONTROL_EXIT,'no-tick':0})
refused_at('paced-case-dropped','paced_evidence','paced observations missing','full',paced_cases=PACED_CASES[:-1])
def float_change(label,fragment,edit,stage='float_evidence'):
    refused_at(label,stage,fragment,'full',float_edit=edit)
def float_case(record,name):
    return next(case for case in record['cases'] if case['name']==name)
float_change('float-case-missing','float observations missing',lambda record:record.update(cases=record['cases'][:-1]))
float_change('float-case-duplicate','float observations missing',lambda record:record.update(cases=record['cases'][:-1]+[record['cases'][0]]))
float_change('float-exit-code-wrong','float control lacks semantic reason',lambda record:float_case(record,'relocated-unsupported').update(exit_code=76))
float_change('float-reason-word-wrong','float control lacks semantic reason',lambda record:float_case(record,'installed-wrong-ulp').update(stderr='unsupported_instruction: synthetic'))
float_change('float-control-passed-not-failed','float control lacks semantic reason',lambda record:float_case(record,'installed-contract-fast').update(status='passed'))
float_change('float-journey-other-core-identity','another Core configuration',lambda record:float_case(record,'relocated').update(core_identity='another-identity'))
float_change('float-image-hash-changed','float artifacts changed',lambda record:record.update(image_sha256='0'*64))
float_change('float-manifest-hash-changed','float artifacts changed',lambda record:record.update(manifest_sha256='0'*64))
refused_at('float-record-absent','float_evidence','missing_artifact','full',omit_float=True)
def tier_evidence_failure(report,policy_value):
    raise ValueError('tier evidence validator reached with '+str(sorted(report)[:2]))
with mock.patch.dict(driver['helpers'],{'validate_tier_evidence':tier_evidence_failure}):
    refused_at('tier-evidence-validator-consulted','evidence','tier evidence validator reached','portable',guard=('compiled_artifact.py','interactive_guest.py','paced_guest.py','float_guest.py'))
def ledger_pin_failure(ledger_bytes,ledger_value):
    raise ValueError('ledger pin validator reached')
with mock.patch.dict(driver['helpers'],{'validate_ledger_pin':ledger_pin_failure}):
    refused_at('ledger-pin-consulted','controls','ledger pin validator reached','portable',guard=('compiled_artifact.py','interactive_guest.py','paced_guest.py','float_guest.py'))
print('PASS: harness_contract actual-core classifications, bounded host doubles, invalid evidence and the check evidence wiring rejected')
