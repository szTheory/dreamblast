"""Canonical configure/build/discover/execute/evidence driver; standard library only."""
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys
import time
import uuid
import xml.etree.ElementTree as ET
root = Path(__file__).resolve().parent.parent
helpers = runpy.run_path(str(root / 'tools/verification.py'))
TIER_FLAG = 'DREAMBLAST_TIER'

def tier_arguments(arguments):
    """Returns (tier, configure arguments). The tier is forced on every configure so a cached tier never leaks."""
    arguments = list(arguments)
    tier = None
    for index, argument in enumerate(arguments):
        text = argument
        if argument == '-D' and index + 1 < len(arguments):
            text = '-D' + arguments[index + 1]
        for prefix in ('-D' + TIER_FLAG + '=', '-D' + TIER_FLAG + ':STRING='):
            if text.startswith(prefix):
                value = text[len(prefix):]
                if value not in helpers['TIERS']:
                    raise ValueError(TIER_FLAG + ' must be portable or full')
                if tier is not None and tier != value:
                    raise ValueError('conflicting ' + TIER_FLAG + ' arguments: ' + tier + ' and ' + value)
                tier = value
    if tier is None:
        tier = 'full'
        arguments.append('-D' + TIER_FLAG + '=full')
    return tier, arguments

def cached_tier(cache_lines):
    """The tier a configured build directory holds, or None when the cache has no tier entry."""
    for line in cache_lines:
        if line.startswith(TIER_FLAG + ':STRING='):
            return line.split('=', 1)[1]
    return None

def main(arguments):
    build = (root / os.environ.get('DREAMBLAST_BUILD_DIR','build')).resolve()
    evidence = build / 'evidence'
    evidence.mkdir(parents=True,exist_ok=True)
    report = {'schema':1,'outcome':'running','run_id':uuid.uuid4().hex,
        'started_unix_ns':time.time_ns(),'started_monotonic_ns':time.monotonic_ns(),'stages':[]}
    report_path = evidence / 'check.json'
    start = time.perf_counter()
    def persist():
        report['total_seconds']=time.perf_counter()-start
        if report.get('outcome') != 'running':
            report['finished_monotonic_ns']=time.monotonic_ns()
            report['ended_unix_ns']=time.time_ns()
        temporary=report_path.with_suffix('.tmp')
        temporary.write_text(json.dumps(report,indent=2)+'\n')
        temporary.replace(report_path)
    def stage(name, command, capture=False):
        timeout=helpers['stage_timeout'](name,tests_timeout)
        before=time.perf_counter()
        try:
            result=subprocess.run(command,cwd=root,capture_output=capture,text=True,timeout=timeout)
        except (OSError,subprocess.TimeoutExpired):
            report['stages'].append({'name':name,'seconds':time.perf_counter()-before,'exit_code':None})
            report['failure_stage']=name
            raise
        report['stages'].append({'name':name,'seconds':time.perf_counter()-before,'exit_code':result.returncode})
        if result.returncode != 0:
            if capture: print(result.stdout+result.stderr,file=sys.stderr)
            report['failure_stage']=name
            raise RuntimeError(name+' command failed')
        return result
    tests_timeout=helpers['TESTS_TIMEOUT_DEFAULT']
    persist()
    try:
        measurement=runpy.run_path(str(root/'tools/measure.py'))
        source_before=measurement['verification_source_hashes'](root)
        report['failure_stage']='configure'
        tier,arguments=tier_arguments(arguments)
        report.pop('failure_stage')
        report['failure_stage']='tests_timeout'
        tests_timeout=helpers['tests_timeout_from_environment'](os.environ)
        report['tests_timeout_seconds']=tests_timeout
        report.pop('failure_stage')
        stage('configure',['cmake','-S',str(root),'-B',str(build),*arguments,'-DBUILD_TESTING=ON','-DDREAMBLAST_ENABLE_RETAIL_PROBE=ON'])
        cache=(build/'CMakeCache.txt').read_text().splitlines()
        if cached_tier(cache)!=tier:
            report['failure_stage']='configure'
            raise ValueError('configured tier '+str(cached_tier(cache))+' differs from requested tier '+tier)
        report['tier']=tier
        config=os.environ.get('DREAMBLAST_CONFIG') or next((x.split('=',1)[1] for x in cache if x.startswith('CMAKE_BUILD_TYPE:STRING=')), '') or 'Release'
        report['configuration']=config
        stage('build',['cmake','--build',str(build),'--config',config])
        report['build_identity']=(build/('identity-'+config+'.txt')).read_text().strip()
        metadata=json.loads((build/('targets-'+config+'.json')).read_text())
        artifacts_before=measurement['artifact_hashes'](metadata)
        inventory=stage('inventory',['ctest','--test-dir',str(build),'-C',config,'--show-only=json-v1'],capture=True)
        report['failure_stage']='inventory'
        policy=helpers['validate_policy'](json.loads((root/'tests/required-suites.json').read_text()))
        names=helpers['validate_tier_inventory'](json.loads(inventory.stdout),policy,tier)
        report.pop('failure_stage',None)
        print('Required enabled inventory verified: '+', '.join(names),flush=True)
        if tier=='full':
            report['failure_stage']='compiled_admission'
            compiled=runpy.run_path(str(root/'tools/compiled_artifact.py'))
            manifest_text=next((x.split('=',1)[1] for x in cache if x.startswith('DREAMBLAST_COMPILED_MANIFEST:FILEPATH=')), '')
            manifest=Path(manifest_text)
            if not manifest.is_absolute(): manifest=root/manifest
            guest_root=compiled['workspace'](manifest.parent.parent)
            admitted=compiled['admit'](guest_root,manifest)
            compiled_before={'manifest_sha256':compiled['sha'](manifest),
                             'image_sha256':admitted['image']['sha256']}
            controls_path=guest_root/'compiled-controls.json'
            controls_path.unlink(missing_ok=True)
            report['failure_stage']='interactive_admission'
            interactive=runpy.run_path(str(root/'tools/interactive_guest.py'))
            interactive_text=next((x.split('=',1)[1] for x in cache if x.startswith('DREAMBLAST_INTERACTIVE_MANIFEST:FILEPATH=')), '')
            interactive_manifest=Path(interactive_text)
            if not interactive_manifest.is_absolute(): interactive_manifest=root/interactive_manifest
            interactive_root=interactive['workspace'](interactive_manifest.parent.parent)
            interactive_admitted=interactive['admit'](interactive_root,guest_root,interactive_manifest)
            interactive_before={'manifest_sha256':compiled['sha'](interactive_manifest),
                                'image_sha256':interactive_admitted['image']['sha256']}
            interactive_controls=interactive_root/'interactive-controls.json'
            interactive_controls.unlink(missing_ok=True)
            report['failure_stage']='paced_admission'
            paced=runpy.run_path(str(root/'tools/paced_guest.py'))
            paced_text=next((x.split('=',1)[1] for x in cache if x.startswith('DREAMBLAST_PACED_MANIFEST:FILEPATH=')), '')
            paced_manifest=Path(paced_text)
            if not paced_manifest.is_absolute(): paced_manifest=root/paced_manifest
            paced_root=paced['workspace'](paced_manifest.parent.parent)
            paced_admitted=paced['admit'](paced_root,guest_root,paced_manifest)
            paced_before={'manifest_sha256':compiled['sha'](paced_manifest),
                          'image_sha256':paced_admitted['image']['sha256']}
            paced_controls=paced_root/'paced-controls.json'
            paced_controls.unlink(missing_ok=True)
            report['failure_stage']='float_admission'
            floating=runpy.run_path(str(root/'tools/float_guest.py'))
            float_text=next((x.split('=',1)[1] for x in cache if x.startswith('DREAMBLAST_FLOAT_MANIFEST:FILEPATH=')), '')
            float_manifest=Path(float_text)
            if not float_manifest.is_absolute(): float_manifest=root/float_manifest
            float_root=floating['workspace'](float_manifest.parent.parent)
            float_admitted=floating['admit'](float_root,guest_root,float_manifest)
            float_before={'manifest_sha256':compiled['sha'](float_manifest),
                          'image_sha256':float_admitted['image']['sha256']}
            float_controls=float_root/'float-controls.json'
            float_controls.unlink(missing_ok=True)
            report.pop('failure_stage',None)
        report['failure_stage']='controls'
        helpers['validate_ctest_custom'](build/'CTestCustom.cmake')
        report.pop('failure_stage')
        report['failure_stage']='costs'
        delivery_wait=helpers['delivery_wait_from_environment'](os.environ)
        report.pop('failure_stage')
        junit=evidence/'ctest.xml'
        helpers['prepare_junit'](junit)
        ctest_base=['ctest','--test-dir',str(build),'-C',config,'--output-on-failure','--no-tests=error']
        if tier=='portable':
            stage('tests',[*ctest_base,'--output-junit',str(junit)])
            before=time.perf_counter()
            report['test_seconds']=helpers['validate_junit'](junit,names)
        else:
            # Cheap first by construction: the portable suites run in their own invocation, then the local-toolchain
            # suites, and the two JUnit files are merged in that order (the report order of one invocation is
            # registration order, not execution order).
            parts=[]
            for label,group in (('portable',policy['portable']),('local',policy['local_toolchain'])):
                part=evidence/('ctest-'+label+'.xml')
                helpers['prepare_junit'](part)
                stage('tests-'+label,[*ctest_base,'-R','^('+'|'.join(group)+')$','--output-junit',str(part)])
                helpers['validate_junit'](part,group)
                parts.append(part)
            before=time.perf_counter()
            helpers['merge_junit'](parts,junit)
            report['test_seconds']=helpers['validate_junit'](junit,names)
        report['suite_order']=list(report['test_seconds'])
        report['costs']=helpers['compute_costs'](report['test_seconds'],policy,tier,delivery_wait)
        for key in ('portable','local_toolchain'):
            if key in report['costs']:
                print('COST tier=%s suites=%d seconds=%.3f'%(key,report['costs'][key]['suites'],report['costs'][key]['seconds']),flush=True)
        for position,row in enumerate(report['costs']['slowest'],1):
            print('COST slowest %d %s seconds=%.3f'%(position,row['name'],row['seconds']),flush=True)
        report['failure_stage']='controls'
        ledger_path=root/'tests/required-controls.json'
        ledger_bytes=ledger_path.read_bytes()
        ledger=json.loads(ledger_bytes.decode('utf-8'),object_pairs_hook=helpers['_pairs'],parse_constant=helpers['_bad_constant'])
        helpers['validate_ledger_pin'](ledger_bytes,ledger)
        applied=helpers['validate_controls'](junit,ledger,names,tier,policy)
        report['controls']={'ledger_sha256':hashlib.sha256(ledger_bytes).hexdigest(),'entries':applied,'tier':tier}
        report.pop('failure_stage')
        if tier=='full':
            controls=compiled['strict'](controls_path)
            required_cases={'installed','relocated','installed-wrong-pixel','installed-unsupported',
                'relocated-wrong-pixel','relocated-unsupported','stale_metadata','foreign_archive',
                'missing_artifact','missing_output','timeout','harness_error'}
            cases=controls.get('cases',[])
            if not isinstance(cases,list) or any(not isinstance(item,dict) for item in cases):
                raise ValueError('compiled observations malformed')
            if controls.get('status')!='passed' or {item.get('name') for item in cases}!=required_cases or len(cases)!=len(required_cases):
                raise ValueError('compiled required observations missing/duplicate/failed')
            if any(item.get('status')!=('passed' if item['name'] in ('installed','relocated') else 'expected_failure') for item in cases):
                raise ValueError('compiled observations skipped or lack semantics')
            if any(item.get('core_identity')!=report['build_identity'] for item in cases if item['name'] in ('installed','relocated')):
                raise ValueError('compiled observations use another Core configuration')
            compiled['admit'](guest_root,manifest)
            if compiled_before!={'manifest_sha256':compiled['sha'](manifest),
                                 'image_sha256':compiled['sha'](guest_root/'guest/guest.bin',65536)} or controls.get('manifest_sha256')!=compiled_before['manifest_sha256']:
                raise ValueError('compiled artifacts changed during check')
            report['compiled_guest']={**compiled_before,'observations':sorted(required_cases),
                                      'controls_sha256':compiled['sha'](controls_path)}
            # Each configuration retains its raw observations after another profile
            # overwrites the shared latest-consumer checkpoint.
            (evidence/'compiled-controls.json').write_bytes(compiled['bounded'](controls_path,65536))
            interactive_record=compiled['strict'](interactive_controls)
            interactive_cases=interactive_record.get('cases',[])
            interactive_required={'installed','relocated','installed-wrong-pixel','relocated-wrong-pixel','installed-unsupported','relocated-unsupported'}
            if (interactive_record.get('status')!='passed' or not isinstance(interactive_cases,list)
                or any(not isinstance(case,dict) for case in interactive_cases)
                or len(interactive_cases)!=len(interactive_required)
                or {case.get('name') for case in interactive_cases}!=interactive_required):
                raise ValueError('interactive observations missing/duplicate/malformed')
            for case in interactive_cases:
                if case['name'] in ('installed','relocated'):
                    if case.get('status')!='passed': raise ValueError('interactive observation skipped')
                    interactive['validate_report'](subprocess.CompletedProcess([],case.get('exit_code'),case.get('stdout',''),''),216,report['build_identity'])
                elif (case.get('status')!='expected_failure'
                      or case.get('exit_code')!=(77 if case['name'].endswith('wrong-pixel') else 75)
                      or not case.get('stderr','').startswith('semantic_mismatch' if case['name'].endswith('wrong-pixel') else 'unsupported_instruction')):
                    raise ValueError('interactive control lacks semantic reason')
            interactive['admit'](interactive_root,guest_root,interactive_manifest)
            if (interactive_before!={'manifest_sha256':compiled['sha'](interactive_manifest),
                                    'image_sha256':compiled['sha'](interactive_root/'guest/guest.bin',65536)}
                or any(interactive_record.get(key)!=value for key,value in interactive_before.items())):
                raise ValueError('interactive artifacts changed during check')
            report['interactive_guest']={**interactive_before,'observations':sorted(interactive_required),
                                         'controls_sha256':compiled['sha'](interactive_controls)}
            (evidence/'interactive-controls.json').write_bytes(compiled['bounded'](interactive_controls,65536))
            report['failure_stage']='paced_evidence'
            paced_record=compiled['strict'](paced_controls)
            paced_cases=paced_record.get('cases',[])
            paced_required={'installed','relocated','installed-wrong-pixel','installed-unsupported','installed-no-tick',
                'relocated-wrong-pixel','relocated-unsupported','relocated-no-tick'}
            paced_exit={'wrong-pixel':77,'unsupported':75,'no-tick':74}
            paced_reason={'wrong-pixel':'semantic_mismatch','unsupported':'unsupported_instruction','no-tick':paced['NO_TICK_PREFIX']}
            if (paced_record.get('status')!='passed' or not isinstance(paced_cases,list)
                or any(not isinstance(case,dict) for case in paced_cases)
                or len(paced_cases)!=len(paced_required)
                or {case.get('name') for case in paced_cases}!=paced_required):
                raise ValueError('paced observations missing/duplicate/malformed')
            for case in paced_cases:
                if case['name'] in ('installed','relocated'):
                    if case.get('status')!='passed' or case.get('core_identity')!=report['build_identity']:
                        raise ValueError('paced observation skipped or uses another Core configuration')
                    paced['validate_report'](subprocess.CompletedProcess([],case.get('exit_code'),case.get('stdout',''),''),
                        paced_admitted['image']['bytes'],report['build_identity'])
                else:
                    control=case['name'].split('-',1)[1]
                    if (case.get('status')!='expected_failure' or case.get('exit_code')!=paced_exit[control]
                        or not case.get('stderr','').startswith(paced_reason[control])):
                        raise ValueError('paced control lacks semantic reason')
            paced['admit'](paced_root,guest_root,paced_manifest)
            if (paced_before!={'manifest_sha256':compiled['sha'](paced_manifest),
                               'image_sha256':compiled['sha'](paced_root/'guest/guest.bin',65536)}
                or any(paced_record.get(key)!=value for key,value in paced_before.items())):
                raise ValueError('paced artifacts changed during check')
            report['paced_guest']={**paced_before,'observations':sorted(paced_required),
                                   'controls_sha256':compiled['sha'](paced_controls)}
            (evidence/'paced-controls.json').write_bytes(compiled['bounded'](paced_controls,65536))
            report['failure_stage']='float_evidence'
            float_record=compiled['strict'](float_controls)
            float_cases=float_record.get('cases',[])
            float_lanes=('installed','relocated')
            float_required=set(float_lanes)|{lane+'-'+mode for lane in float_lanes for mode in floating['DETERMINISM']}\
                |{lane+'-'+control[0] for lane in float_lanes for control in floating['CONTROLS']}
            float_contract={control[0]:(control[1],control[2]) for control in floating['CONTROLS']}
            if (float_record.get('status')!='passed' or not isinstance(float_cases,list)
                or any(not isinstance(case,dict) for case in float_cases)
                or len(float_cases)!=len(float_required)
                or {case.get('name') for case in float_cases}!=float_required):
                raise ValueError('float observations missing/duplicate/malformed')
            float_bytes=float_admitted['image']['bytes']
            for case in float_cases:
                lane,_,mode=case['name'].partition('-')
                if not mode:
                    if case.get('status')!='passed' or case.get('core_identity')!=report['build_identity']:
                        raise ValueError('float observation skipped or uses another Core configuration')
                    value=floating['validate_report'](subprocess.CompletedProcess([],case.get('exit_code'),case.get('stdout',''),case.get('stderr','')),
                        float_bytes,report['build_identity'])
                    if case.get('report')!=value:
                        raise ValueError('float observation report differs from its output')
                elif mode in floating['DETERMINISM']:
                    if case.get('status')!='passed' or not isinstance(case.get('report'),dict):
                        raise ValueError('float determinism observation skipped or malformed')
                    floating['validate_determinism'](subprocess.CompletedProcess([],case.get('exit_code'),json.dumps(case['report']),''),
                        mode,float_bytes,report['build_identity'])
                else:
                    code,reason=float_contract[mode]
                    word=re.match(r'[a-z_]+',case.get('stderr','') if isinstance(case.get('stderr'),str) else '')
                    if case.get('status')!='expected_failure' or case.get('exit_code')!=code or word is None or word.group()!=reason:
                        raise ValueError('float control lacks semantic reason')
            floating['admit'](float_root,guest_root,float_manifest)
            if (float_before!={'manifest_sha256':compiled['sha'](float_manifest),
                               'image_sha256':compiled['sha'](float_root/'guest/guest.bin',65536)}
                or float_record.get('manifest_sha256')!=float_before['manifest_sha256']
                or float_record.get('image_sha256')!=float_before['image_sha256']):
                raise ValueError('float artifacts changed during check')
            report['float_guest']={**float_before,'observations':sorted(float_required),
                                   'controls_sha256':compiled['sha'](float_controls)}
            (evidence/'float-controls.json').write_bytes(compiled['bounded'](float_controls,65536))
            report.pop('failure_stage',None)
        report['stages'].append({'name':'evidence','seconds':time.perf_counter()-before,'exit_code':0})
        report['artifacts']=measurement['artifact_hashes'](metadata)
        if source_before!=measurement['verification_source_hashes'](root) or artifacts_before!=report['artifacts']:
            raise ValueError('verification inputs/artifacts changed during check')
        report['executed']=names
        helpers['validate_tier_evidence'](report,policy)
        report['outcome']='passed'
        persist()
        print('PASS: fresh executed evidence validated'+('; tier portable (no compiled or interactive guest evidence)' if tier=='portable' else '')+'; timings in build-local evidence/check.json')
        if os.environ.get('DREAMBLAST_CI_REPORT') == '1': print('CHECK_REPORT '+json.dumps(report,sort_keys=True))
        return 0
    except (OSError,ValueError,KeyError,TypeError,RuntimeError,ET.ParseError,subprocess.TimeoutExpired) as error:
        report['outcome']='failed'
        report.setdefault('failure_stage','evidence')
        report['error']=type(error).__name__+': '+str(error)
        persist()
        print('FAIL: '+report['failure_stage']+': '+str(error),file=sys.stderr)
        if os.environ.get('DREAMBLAST_CI_REPORT') == '1': print('CHECK_REPORT '+json.dumps(report,sort_keys=True))
        return 1
if __name__=='__main__':
    raise SystemExit(main(sys.argv[1:]))
