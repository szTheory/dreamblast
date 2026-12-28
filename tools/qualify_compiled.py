#!/usr/bin/env python3
"""Read-only qualification of current compiled guests and retained execution."""
import argparse
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import re
import subprocess
import sys

ROOT=Path(__file__).resolve().parent.parent

def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path)
    value=importlib.util.module_from_spec(spec);sys.modules[name]=value;spec.loader.exec_module(value)
    return value

common=module('qualification_artifact',ROOT/'tools/compiled_artifact.py')
interactive=module('qualification_guest',ROOT/'tools/interactive_guest.py')
host=module('qualification_old_host',ROOT/'tools/check_host.py')
native=module('qualification_native',ROOT/'tools/check_interactive_host.py')
measure=module('qualification_measure',ROOT/'tools/measure.py')
verification=module('qualification_verification',ROOT/'tools/verification.py')
class Refusal(ValueError):pass

def require(condition,reason):
    if not condition:raise Refusal(reason)

def path(value,base=ROOT):
    candidate=Path(value)
    candidate=candidate if candidate.is_absolute() else base/candidate
    require(candidate.is_relative_to(ROOT),'unsafe artifact path')
    relative=candidate.relative_to(ROOT)
    require('..' not in relative.parts,'unsafe artifact traversal')
    cursor=ROOT
    for part in relative.parts:
        cursor=cursor/part
        require(not cursor.is_symlink(),'artifact link refused')
    require(candidate.resolve().is_relative_to(ROOT),'artifact escapes repository')
    return candidate

def read_json(value,maximum=1024*1024):
    payload=common.bounded(path(value),maximum)
    def pairs(items):
        result={}
        for key,item in items:
            require(key not in result,'duplicate JSON key');result[key]=item
        return result
    def bad(_):raise Refusal('nonfinite JSON value')
    def integer(value):
        require(len(value.lstrip('-'))<=20,'JSON integer exceeds metadata bounds')
        result=int(value);require(-(1<<63)<=result<(1<<64),'JSON integer exceeds metadata bounds');return result
    def floating(value):
        result=float(value);require(math.isfinite(result),'nonfinite JSON value');return result
    try:
        result=json.loads(payload.decode(),object_pairs_hook=pairs,parse_constant=bad,parse_float=floating,parse_int=integer)
    except (UnicodeError,json.JSONDecodeError,RecursionError) as error:raise Refusal('malformed bounded JSON') from error
    require(isinstance(result,dict),'JSON object required')
    return result

def sha(value,maximum=256*1024*1024):return common.sha(path(value),maximum)

def archive_relation(built,installed):
    """One observed BSD index-date transform; every other byte remains exact."""
    require(isinstance(built,bytes) and isinstance(installed,bytes),'archive bytes required')
    if built==installed:return 'byte-identical'
    require(len(built)==len(installed) and len(built)>=88,'archive length differs')
    require(built[:8]==installed[:8]==b'!<arch>\n','unknown archive magic')
    require(built[8:24]==installed[8:24]==b'#1/20           ','unknown archive first header')
    require(built[66:68]==installed[66:68]==b'`\n' and
        built[68:88]==installed[68:88]==b'__.SYMDEF SORTED\0\0\0\0','unknown archive index name')
    require(re.fullmatch(rb'[0-9]+ *',built[24:36]) and re.fullmatch(rb'[0-9]+ *',installed[24:36]),'invalid archive index date')
    require(built[:24]==installed[:24] and built[36:]==installed[36:],'archive content changed outside index date')
    return 'identical-except-BSD-symbol-index-timestamp'

def inventory(rows,expected):
    require(isinstance(rows,list) and all(isinstance(row,dict) for row in rows),'malformed observation inventory')
    names=[row.get('name') for row in rows]
    require(all(isinstance(name,str) for name in names),'observation name is malformed')
    require(len(names)==len(expected) and set(names)==set(expected),'missing duplicate or unknown observations')
    return {row['name']:row for row in rows}

COMPILED_CASES={'installed','relocated','installed-wrong-pixel','relocated-wrong-pixel',
    'installed-unsupported','relocated-unsupported','stale_metadata','foreign_archive',
    'missing_artifact','missing_output','timeout','harness_error'}
INTERACTIVE_CASES={name for name in COMPILED_CASES if name.startswith(('installed','relocated'))}

def validate_controls(value,identity,image,manifest,continuing=False):
    require(type(value.get('schema')) is int and value['schema']==1 and value.get('status')=='passed','controls did not pass')
    require(value.get('image_sha256')==image and value.get('manifest_sha256')==manifest,'stale guest controls')
    rows=inventory(value.get('cases'),INTERACTIVE_CASES if continuing else COMPILED_CASES)
    for name,row in rows.items():
        require(all(type(row[field]) is str for field in ('stdout','stderr') if field in row),'control stream is not text')
        if name in ('installed','relocated'):
            require(row.get('status')=='passed' and type(row.get('exit_code')) is int and all(type(row.get(field)) is str for field in ('stdout','stderr')),'positive skipped or malformed')
            result=subprocess.CompletedProcess([],row['exit_code'],row['stdout'],row['stderr'])
            if continuing:interactive.validate_report(result,216,identity)
            else:
                require(row.get('core_identity')==identity and common.classify(result)=='passed','foreign or false compiled positive')
        else:
            require(row.get('status')=='expected_failure','control was not an expected failure')
            if name.endswith(('wrong-pixel','unsupported')):
                reason='semantic_mismatch' if name.endswith('wrong-pixel') else 'unsupported_instruction'
                require(type(row.get('exit_code')) is int and row['exit_code']==(77 if reason=='semantic_mismatch' else 75),'wrong negative exit')
                if continuing:require(row.get('stderr','').startswith(reason),'wrong negative reason')
                else:require(common.classify(subprocess.CompletedProcess([],row['exit_code'],row.get('stdout',''),row.get('stderr','')))==reason,'wrong negative reason')
            elif name in ('stale_metadata','foreign_archive'):
                require(type(row.get('exit_code')) is int and row['exit_code']==(1 if name=='stale_metadata' else 73) and row.get('observed') is True,'package control failed')
            elif name in ('missing_artifact','missing_output'):
                channel='stderr' if name=='missing_artifact' else 'stdout'
                require(type(row.get('exit_code')) is int and type(row.get(channel)) is str,'missing artifact/output control record')
                result=subprocess.CompletedProcess([],row['exit_code'],row.get('stdout',''),row.get('stderr',''))
                require(common.classify(result)==name,'wrong missing artifact/output reason')
            else:
                require(isinstance(row.get('detail'),str) and row['detail'].startswith(name),'wrong timeout/harness reason')
    return sorted(rows)

def latest(directory):
    directory=path(directory)
    marker=path(directory/'latest-run.txt')
    run=common.bounded(marker,128).decode('ascii').strip()
    require(re.fullmatch('[0-9a-f]{32}',run) is not None,'invalid latest run marker')
    return run,path(directory/'runs'/run)

def canonical(build,config,compiled,scene,toolchain,scratch):
    build=path(build);record=read_json(build/'evidence/check.json')
    targets=read_json(build/('targets-'+config+'.json'))
    identity=common.bounded(path(build/('identity-'+config+'.txt')),128).decode().strip()
    require(re.fullmatch(r'dreamblast-[0-9a-f]{64}',identity) is not None,'invalid build identity')
    require(type(record.get('schema')) is int and record['schema']==1,'unknown canonical schema')
    require(type(record.get('total_seconds')) in (int,float) and 0<record['total_seconds']<=86400 and math.isfinite(record['total_seconds']),'canonical duration is malformed')
    for key in ('archive','runner','benchmark'):
        target=path(targets[key]);require(target.is_relative_to(build),'foreign build target')
        common.bounded(target,256*1024*1024)
    common.bounded(path(build/'evidence/ctest.xml'),4*1024*1024)
    try:checked=host.accept_canonical_check(build,config,identity,targets,path(targets['archive']))
    except host.CheckFailure as error:
        raise Refusal('public_text: '+str(error)) if error.category=='PUBLIC_TEXT' else error
    require(checked is not None,'stale missing or incomplete canonical '+config)
    if config=='Release':require(targets.get('sanitizers')=='OFF','Release profile is not uninstrumented')
    inventories={}
    for label,data,root,continuing in (('compiled_guest',compiled,toolchain,False),('interactive_guest',scene,scratch,True)):
        filename='interactive-controls.json' if continuing else 'compiled-controls.json'
        controls_path=path(build/'evidence'/filename);controls=read_json(controls_path)
        summary=record.get(label,{})
        expected={'image_sha256':data['image']['sha256'],'manifest_sha256':sha(root/'guest/manifest.json')}
        require(all(summary.get(k)==v for k,v in expected.items()) and summary.get('controls_sha256')==sha(controls_path),'canonical control link differs')
        names=validate_controls(controls,identity,expected['image_sha256'],expected['manifest_sha256'],continuing)
        require(summary.get('observations')==names,'canonical observed inventory differs')
        inventories[label]=names
    return {'configuration':config,'identity':identity,'archive':path(targets['archive']),
        'archive_sha256':sha(targets['archive']),'host_seconds':record['total_seconds'],'canonical':checked,'inventories':inventories,
        'record':record,'evidence':{key:checked[key] for key in ('run_id','report_path','report_sha256','junit_path','junit_sha256','source_manifest_sha256')},
        'control_evidence':{key:record[key] for key in ('compiled_guest','interactive_guest')}}

def old_native(directory,release):
    run,folder=latest(directory);parent=read_json(folder/'report.json');scene=read_json(folder/'scene-qualification.json')
    require(type(scene.get('schema')) is int and scene['schema']==1,'unknown old scene schema')
    errors=host.validate_success_report(parent,run,ROOT)
    errors+=host.validate_scene_qualification(scene,run,folder,ROOT)
    require(not errors,'old native qualification: '+'; '.join(errors))
    require(parent.get('core_build_id')==release['identity'] and scene['canonical_check']['run_id']==release['record']['run_id'], 'old native uses another Release run')
    require(scene['canonical_check']['report_sha256']==sha(path(directory).parent/'evidence/check.json'),'old native check digest differs')
    require(parent.get('source_files_after')==host.source_files_manifest(),'old native source map is stale')
    return {'run_id':run,'report':str(folder.relative_to(ROOT)/'report.json'),'report_sha256':sha(folder/'report.json'),
        'scene_sha256':sha(folder/'scene-qualification.json')}

def compiled_native(scratch,toolchain,data,release):
    run,folder=latest(scratch/'native');parent=read_json(folder/'report.json')
    require(type(parent.get('schema')) is int and parent['schema']==1 and parent.get('status')=='passed' and parent.get('action')=='verify-controls' and parent.get('run_id')==run,'native parent is not current complete controls')
    require(set(parent)=={'schema','run_id','action','status','stages','native_results','durations_seconds','limits','identity','production_smoke','observations','limitations'},'unknown or missing native parent fields')
    require(isinstance(parent.get('identity'),dict),'native identity is malformed')
    durations=parent.get('durations_seconds')
    require(isinstance(durations,dict) and set(durations)=={'total'},'native duration object differs')
    total=durations['total']
    require(type(total) in (int,float) and 0<total<=86400 and math.isfinite(total),'native host duration differs')
    limits=parent.get('limits')
    require(isinstance(limits,dict) and set(limits)=={'child_timeout_seconds','foreground_preflight_seconds','output_bytes'} and all(type(limits[key]) is int for key in limits) and 1<=limits['child_timeout_seconds']<=60 and limits['foreground_preflight_seconds']==5 and limits['output_bytes']==262144,'native resource limits differ')
    ident=parent['identity']
    require(ident.get('core_build_id')==release['identity'] and ident.get('core_build_id_before_build')==release['identity'],'native Core identity differs')
    require(ident.get('manifest_sha256')==sha(scratch/'guest/manifest.json') and ident.get('image_sha256')==data['image']['sha256'] and ident.get('image_bytes')==216,'native guest link differs')
    for key,value in (('guest_sources',data['sources']),('guest_recipes',data['recipes']),('guest_tools',data['tools'])):
        require(ident.get(key)==value,'native '+key+' differs')
    for fields,digest,inputs in (('host_source_files','host_source_sha256',native.HOST_INPUTS),('core_source_files','core_source_sha256',native.CORE_INPUTS)):
        actual=native._source_hashes(inputs)
        require(ident.get(fields)==actual and ident.get(digest)==native._manifest_digest(actual) and ident.get(digest+'_after_build')==ident[digest], 'native sources changed')
    require(ident.get('old_guest_sha256')==native.OLD_GUEST_SHA256 and sha(folder/'interactive.bin',1024)==native.OLD_GUEST_SHA256,'legacy target resource changed')
    sdk=path(folder/'sdk/lib/libdreamblast_core.a');config=path(folder/'sdk/lib/cmake/Dreamblast/DreamblastConfig.cmake')
    require(sha(sdk)==ident.get('sdk_archive_sha256') and sha(config)==ident.get('installed_package_sha256'),'installed SDK changed')
    relation=archive_relation(common.bounded(release['archive'],16*1024*1024),common.bounded(sdk,16*1024*1024))
    build=folder/'host-build'
    for name,key in (('dreamblast-interactive-host','host_executable_sha256'),('dreamblast-interactive-selftest','selftest_executable_sha256')):
        bundle=path(build/(name+'.app'))
        require(sha(bundle/'Contents/MacOS'/name)==ident[key] and sha(bundle/'Contents/Resources/guest.bin',65536)==data['image']['sha256'],'native bundle changed')
    stages=inventory(parent.get('stages'),{'core_release_build','install_current_sdk','native_configure','native_build','legacy_fixture_encode','production_background_smoke','native-positive','native-suppress-input','native-wrong-pixel','native-missing-output'})
    require(all(type(row.get('duration_seconds')) in (int,float) and 0<=row['duration_seconds']<=65 and math.isfinite(row['duration_seconds']) for row in stages.values()),'native stage duration is malformed')
    require(all(row.get('category')=='PASS' and type(row.get('exit_code')) is int and row['exit_code']==0 for row in stages.values()),'native stage failed')
    rows=inventory(parent.get('native_results'),{'positive','suppress-input','wrong-pixel','missing-output'})
    for mode,row in rows.items():
        expected_name='native-'+mode;expected_path=f'native/runs/{run}/{expected_name}.json'
        require(row.get('report')==expected_path,'foreign native child path')
        child=read_json(scratch/expected_path);stage=stages[expected_name]
        require(type(stage.get('pid')) is int and stage['pid']>1 and stage['pid']==row.get('pid') and stage.get('launched_executable_sha256')==ident['selftest_executable_sha256'],'native launched-process linkage differs')
        errors=native.validate_native_report(child,mode=mode,run_id=run,pid=stage['pid'],build_id=release['identity'],
            image_sha256=data['image']['sha256'],executable_sha256=ident['selftest_executable_sha256'],
            expected_failure=native.NEGATIVE_REASONS.get(mode))
        require(not errors,'native child '+mode+': '+'; '.join(errors))
        require(row.get('status')==('passed' if mode=='positive' else 'expected_failure') and stage.get('app_declared_exit_code')==(0 if mode=='positive' else 1),'native child declared result differs')
        if mode!='positive':require(row.get('expected_reason')==native.NEGATIVE_REASONS[mode],'native reason link differs')
    smoke=parent.get('production_smoke',{});require(isinstance(smoke,dict),'production smoke object differs');smoke_path=f'native/runs/{run}/production_background_smoke.json'
    require(smoke.get('status')=='passed' and smoke.get('report')==smoke_path,'missing production default smoke')
    raw=read_json(scratch/smoke_path);stage=stages['production_background_smoke'];progress=raw.get('interactive_guest',{})
    require(isinstance(progress,dict) and all(type(progress.get(key)) is int for key in ('poll','busy','sampled','raw_pixel','retired')) and progress['retired']>0,'production progress is malformed')
    require(type(raw.get('pid')) is int and raw['pid']>1 and type(raw.get('api_revision')) is int and raw['api_revision']==host.API_REVISION and progress.get('image_sha256')==data['image']['sha256'],'production API/image differs')
    require(raw.get('run_id')==run and raw.get('pid')==stage.get('pid')==smoke.get('pid') and raw.get('executable_sha256')==ident['host_executable_sha256'] and stage.get('launched_executable_sha256')==ident['host_executable_sha256'],'production process differs')
    require(raw.get('build_id')==release['identity'] and raw.get('fixture_sha256')==data['image']['sha256'] and raw.get('fixture_mode')=='bundle_default' and raw.get('window_visible')==1 and raw.get('window_key')==0 and raw.get('application_active')==0,'production background identity differs')
    require(progress.get('has_progress') is True and type(progress.get('poll')) is int and progress['poll']>0 and progress.get('busy')==0 and progress.get('sampled')==65535 and progress.get('raw_pixel_available') is True and progress.get('raw_pixel')==2016,'production guest output differs')
    expected_obs=['appkit_keydown','guest_completed_poll','raw_frame_pixel','provider_pixel','production_draw','appkit_keyup','reset_replay','suppressed_input_control','wrong_expected_pixel_control','missing_output_control']
    require(parent.get('observations')==expected_obs,'native summary observations differ')
    return {'run_id':run,'report':str((folder/'report.json').relative_to(ROOT)),'report_sha256':sha(folder/'report.json'),
        'sdk_archive_sha256':sha(sdk),'archive_relationship':relation,'selftest_sha256':ident['selftest_executable_sha256'],'host_seconds':total,'limits':limits}

def validate_qualification(release_build,sanitizer_build,toolchain,scratch,old_native_dir):
    toolchain=path(toolchain);scratch=path(scratch)
    # Existing roots only: ownership helpers which create directories are not called.
    for owner_file,expected in ((toolchain/'.dreamblast-bootstrap-root.json',{'owner':'tools/compiled_guest.py','schema':1,'scratch_root':toolchain.name}),
            (scratch/'.interactive-owner.json',{'owner':'tools/interactive_guest.py','schema':1})):
        owner=read_json(owner_file)
        require(owner==expected and type(owner.get('schema')) is int,'workspace ownership differs')
    compiled=common.admit(toolchain,path(toolchain/'guest/manifest.json'))
    scene=interactive.admit(scratch,toolchain)
    require(compiled['rights']==scene['rights']==common.RIGHTS and compiled['runtime_objects']==scene['runtime_objects']==[],'rights/runtime differ')
    require(compiled['image']['bytes']==172 and scene['image']['bytes']==216,'guest inventory differs')
    release=canonical(release_build,'Release',compiled,scene,toolchain,scratch)
    sanitized=canonical(sanitizer_build,'Debug',compiled,scene,toolchain,scratch)
    require(release['identity']!=sanitized['identity'],'configuration identities were conflated')
    old=old_native(old_native_dir,release);new=compiled_native(scratch,toolchain,scene,release)
    return {'schema':1,'status':'passed','scope':'local-compiled-journey','configurations':[
        {k:value for k,value in item.items() if k in ('configuration','identity','archive_sha256','inventories','evidence','control_evidence','host_seconds')}
        for item in (release,sanitized)],'old_native':old,'compiled_native':new,
        'guests':{'compiled':{'image_sha256':compiled['image']['sha256'],'manifest_sha256':sha(toolchain/'guest/manifest.json')},
                  'interactive':{'image_sha256':scene['image']['sha256'],'manifest_sha256':sha(scratch/'guest/manifest.json')}},
        'rights':common.RIGHTS,'runtime_objects':[],'assets':[],
        'limits':['Hosted CI not run.','No physical pixels, audible playback or hardware timing qualification.',
                  'No general ELF/KOS/runtime, firmware/disc boot or retail software qualification.']}

def write_output(value,output):
    output=path(output);owned=ROOT/'build-phase11'
    require(output.parent==owned,'qualification output must be directly under build-phase11')
    require(not owned.is_symlink(),'output root link refused')
    created=not owned.exists()
    owned.mkdir(exist_ok=True);marker=owned/'.qualification-owner.json'
    owner={'schema':1,'owner':'tools/qualify_compiled.py'}
    if created:common.write(marker,owner)
    saved=read_json(marker)
    require(saved==owner and type(saved.get('schema')) is int,'qualification output ownership differs')
    common.write(output,value)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for flag,default in (('release-build','build-phase9-core'),('sanitizer-build','build-phase9-sanitized'),
        ('toolchain','build-phase9'),('scratch','build-phase10'),('old-native-dir','build-phase9-core/host-check'),
        ('output','build-phase11/qualification.json')):p.add_argument('--'+flag,default=default)
    args=p.parse_args()
    try:
        result=validate_qualification(args.release_build,args.sanitizer_build,args.toolchain,args.scratch,args.old_native_dir)
    except (OSError,ValueError,KeyError,TypeError,IndexError,RecursionError) as error:
        result={'schema':1,'status':'failed','error':str(error)}
    try:write_output(result,args.output)
    except (OSError,ValueError) as error:print(str(error),file=sys.stderr);return 1
    print(json.dumps(result,sort_keys=True))
    return 0 if result['status']=='passed' else 1
if __name__=='__main__':raise SystemExit(main())
