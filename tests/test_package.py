"""Fresh installed/relocated consumers and exact artifact mismatch controls."""
from pathlib import Path
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import contextlib
import importlib.util
import json
import secrets
import runpy
if not __debug__:
    raise RuntimeError('Assertions must be enabled')
root, build = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
config, compiler = sys.argv[3:5]
compiled = None
compiled_root = None
interactive=None
interactive_root=None
paced=None
paced_root=None
float_guest=None
float_root=None
video=None
video_root=None
if len(sys.argv) != 5:
    assert len(sys.argv) in (7,9,11,13,15) and sys.argv[5] == '--compiled-manifest'
    selected_manifest = Path(sys.argv[6]).resolve()
    spec = importlib.util.spec_from_file_location('compiled_artifact', root / 'tools/compiled_artifact.py')
    compiled = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(compiled)
    compiled_root = compiled.workspace(selected_manifest.parent.parent)
    compiled_data = compiled.admit(compiled_root, selected_manifest)
    consumers=compiled_root/'consumers'
    if consumers.is_symlink(): raise ValueError('consumer directory must be owned and contained')
    consumers.mkdir(exist_ok=True)
    if len(sys.argv)>=9:
        assert sys.argv[7]=='--interactive-manifest'
        spec2=importlib.util.spec_from_file_location('interactive_guest',root/'tools/interactive_guest.py')
        interactive=importlib.util.module_from_spec(spec2);spec2.loader.exec_module(interactive)
        interactive_root=interactive.workspace(Path(sys.argv[8]).resolve().parent.parent)
        interactive_data=interactive.admit(interactive_root,compiled_root,Path(sys.argv[8]).absolute())
    if len(sys.argv)>=11:
        assert sys.argv[9]=='--paced-manifest'
        spec3=importlib.util.spec_from_file_location('paced_guest',root/'tools/paced_guest.py')
        paced=importlib.util.module_from_spec(spec3);spec3.loader.exec_module(paced)
        paced_root=paced.workspace(Path(sys.argv[10]).resolve().parent.parent)
        paced_data=paced.admit(paced_root,compiled_root,Path(sys.argv[10]).absolute())
    if len(sys.argv)>=13:
        assert sys.argv[11]=='--float-manifest'
        spec4=importlib.util.spec_from_file_location('float_guest',root/'tools/float_guest.py')
        float_guest=importlib.util.module_from_spec(spec4);spec4.loader.exec_module(float_guest)
        float_root=float_guest.workspace(Path(sys.argv[12]).resolve().parent.parent)
        float_data=float_guest.admit(float_root,compiled_root,Path(sys.argv[12]).absolute())
    if len(sys.argv)==15:
        assert sys.argv[13]=='--video-manifest'
        spec5=importlib.util.spec_from_file_location('video_guest',root/'tools/video_guest.py')
        video=importlib.util.module_from_spec(spec5);spec5.loader.exec_module(video)
        video_root=video.workspace(Path(sys.argv[14]).resolve().parent.parent)
        video_data=video.admit(video_root,compiled_root,Path(sys.argv[14]).absolute())
env = os.environ.copy()
for key in list(env):
    if key.lower().startswith(('dreamblast_dir','dreamblast_root','cmake_prefix_path')):
        env.pop(key)
configuration = ['--config', config] if config else []
def run(args, check=True):
    result = subprocess.run([str(x) for x in args], capture_output=True, text=True, timeout=25, env=env)
    if check and result.returncode != 0:
        raise RuntimeError((args,result.returncode,result.stdout,result.stderr))
    return result
project_version = runpy.run_path(str(root/'tools/verification.py'))['project_version'](root)
work_context = tempfile.TemporaryDirectory(prefix='dreamblast-package-') if compiled is None else contextlib.nullcontext(
    tempfile.mkdtemp(prefix='package-', dir=(compiled_root/'consumers')))
with work_context as temp:
    work = Path(temp)
    identity = (build / ('identity-' + config + '.txt')).read_text().strip()
    assert identity.startswith('dreamblast-')
    if compiled is not None:
        compiled.write(work/'.compiled-work-owner.json',{'schema':1,'configuration':config})
    prefix = work / 'sdk'
    run(['cmake','--install',build,'--prefix',prefix,*configuration])
    assert (prefix / 'include/dreamblast/dreamblast.h').is_file()

    def configure(selected, tag, expected, check=True):
        source, consumer_build = work / (tag+'-source'), work / (tag+'-build')
        shutil.copytree(root / 'tests/consumer',source)
        configs = list(selected.rglob('DreamblastConfig.cmake'))
        assert len(configs)==1
        result = run(['cmake','-S',source,'-B',consumer_build,'-DCMAKE_C_COMPILER='+compiler,
             '-DCMAKE_BUILD_TYPE='+config,'-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF',
             '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF','-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF',
             '-DCMAKE_PREFIX_PATH='+str(selected),'-DDreamblast_DIR='+str(configs[0].parent),
             '-DDreamblast_EXPECTED_PREFIX='+str(selected),'-DDreamblast_EXPECTED_VERSION='+project_version,'-DDreamblast_EXPECTED_BUILD_ID='+expected],check=check)
        return consumer_build,result

    def build_consumer(directory):
        run(['cmake','--build',directory,*configuration])
        executables = list(directory.rglob('consumer.exe' if os.name=='nt' else 'consumer'))
        assert len(executables)==1
        return executables[0]

    # The disc is generated at test time from a random seed; the expected marker comes from the
    # generator alone, never from a consumer's output.
    disc_image_spec = importlib.util.spec_from_file_location('disc_image', root / 'tools/disc_image.py')
    disc_image = importlib.util.module_from_spec(disc_image_spec)
    disc_image_spec.loader.exec_module(disc_image)
    disc_seed = secrets.token_hex(8)
    disc_directory = work / 'disc'
    disc_directory.mkdir()
    gdi = disc_image.build(disc_seed, 'a').write(disc_directory)

    # Variant c reads a second file at guest time, so its trace needs an attached reader; the oracle is
    # the independent Python trace of the generated disc.
    second_directory = work / 'disc-c'
    second_directory.mkdir()
    second_disc = disc_image.build(disc_seed, 'c')
    second_gdi = second_disc.write(second_directory)
    second_trace = disc_image.expected_trace(second_disc, disc_image.SCRIPT)[0].hex()

    def trace_matches(reported, expected):
        # The one comparison behind the attach journey and its wrong-trace control.
        return reported == expected

    def consumer_trace(executable):
        consumed = run([executable, second_gdi], check=False)
        key, separator, reported = consumed.stdout.removesuffix('\n').partition('=')
        return consumed, (reported if key == 'serial_hex' and separator else None)

    def marker_matches(reported, seed):
        # The one comparison behind the journey and its wrong-marker control.
        return reported == disc_image.marker_for(seed).hex()

    def disc_case(directory, name, selected):
        if os.name != 'posix':
            return
        candidates = list(directory.rglob('disc-consumer'))
        assert len(candidates) == 1
        consumed = run([candidates[0], gdi])
        key, separator, reported = consumed.stdout.removesuffix('\n').partition('=')
        assert key == 'serial_hex' and separator and marker_matches(reported, disc_seed), (consumed.stdout, consumed.stderr)
        command = run([selected / 'bin/dreamblast-disc-boot', '--disc', gdi])
        report = json.loads(command.stdout)
        assert report['status'] == 'returned' and marker_matches(report['serial_hex'], disc_seed), report
        attached, traced = consumer_trace(candidates[0])
        assert attached.returncode == 0 and traced is not None and trace_matches(traced, second_trace), (attached.stdout, attached.stderr)
        print('JOURNEY disc-attach ' + name + ': the consumer booted the second-file disc through dbdisc_attach and printed the oracle trace')
        print('JOURNEY disc ' + name + ': outside consumer and installed command booted the generated disc and printed its marker')
        return report['serial_hex']

    def disc_controls(reported, selected, directory):
        if os.name != 'posix':
            return
        controls = list(directory.rglob('disc-consumer-control'))
        assert len(controls) == 1
        omitted, traced = consumer_trace(controls[0])
        assert omitted.returncode != 0 or traced is None or not trace_matches(traced, second_trace), 'the consumer without the attach reproduced the trace'
        print('CONTROL disc-no-attach: the consumer built without the attach does not reproduce the oracle trace')
        flipped = bytearray(bytes.fromhex(second_trace))
        flipped[0] ^= 1
        assert not trace_matches(second_trace, bytes(flipped).hex()), 'a flipped oracle was accepted'
        print('CONTROL disc-wrong-trace: a one-byte-flipped oracle is refused')
        other_seed = disc_seed + '-other'
        assert not marker_matches(reported, other_seed), 'the marker of another seed was accepted'
        print('CONTROL disc-wrong-marker: the marker of another seed is refused')
        missing = run([selected / 'bin/dreamblast-disc-boot', '--disc', disc_directory / 'absent.gdi'], check=False)
        report = json.loads(missing.stdout)
        assert missing.returncode == 3 and report['status'] == 'refused' and report['reason'] == 'gdi_unreadable', (missing.returncode, missing.stdout, missing.stderr)
        print('CONTROL disc-missing: the installed command refuses a nonexistent image with gdi_unreadable')

    def require_disc(selected):
        # A POSIX package without the disc surface is a failure, never a skip.
        if os.name != 'posix':
            return
        for relative in ('include/dreamblast/dreamblast_disc.h', 'bin/dreamblast-disc-boot'):
            assert (selected / relative).is_file(), 'installed disc file is missing: ' + relative
        assert len(list(selected.rglob('libdreamblast_disc.a'))) == 1, 'installed disc archive is missing'
        exported = ''.join(path.read_text() for path in selected.rglob('DreamblastTargets.cmake'))
        assert 'Dreamblast::disc' in exported, 'disc target is not exported'
        header = (selected / 'include/dreamblast/dreamblast_disc.h').read_text()
        assert 'DBDISC_API_REVISION' in header and 'dbdisc_boot_alloc' not in header, 'installed disc header declares a test seam'
        assert not list(selected.rglob('dreamblast_disc_internal.h')), 'private disc header was installed'

    def system_case(directory, name):
        # TRAPA entry and RTE return through the public SDK, with named-reason controls.
        candidates = list(directory.rglob('system-consumer.exe' if os.name=='nt' else 'system-consumer'))
        assert len(candidates)==1
        positive = run([candidates[0],'positive'])
        assert positive.stdout.startswith('PASS: system_tracer'), (positive.stdout, positive.stderr)
        assert '\nPASS: system_forms ' in positive.stdout, (positive.stdout, positive.stderr)
        controls = (
            ('wrong-vector','FAIL: system_tracer stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C00FE00 opcode=0x0000'),
            ('wrong-literal','FAIL: system_tracer mismatch:tra observed=0x00000054'),
            ('missing-output','FAIL: system_tracer missing-output'))
        assert len({line for _, line in controls})==3
        for mode, line in controls:
            result = run([candidates[0],mode],check=False)
            assert result.returncode != 0 and result.stdout.strip()==line, (mode,result.returncode,result.stdout,result.stderr)
        print('JOURNEY system '+name+': TRAPA entry, RTE return and the LDC/STC/.L/SGR breadth guest passed; wrong-vector, wrong-literal and missing-output each failed with their own reason')

    def timer_case(directory, name):
        # TMU0 underflow interrupt and RTE return through the public SDK, with named-reason controls.
        candidates = list(directory.rglob('timer-consumer.exe' if os.name=='nt' else 'timer-consumer'))
        assert len(candidates)==1
        positive = run([candidates[0],'positive'])
        assert positive.stdout.startswith('PASS: timer_tracer'), (positive.stdout, positive.stderr)
        controls = (
            ('wrong-vector','FAIL: timer_tracer stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010600 opcode=0x0000'),
            ('wrong-expected-value','FAIL: timer_tracer mismatch:intevt observed=0x00000400'),
            ('missing-output','FAIL: timer_tracer missing-output'))
        assert len({line for _, line in controls})==3
        for mode, line in controls:
            result = run([candidates[0],mode],check=False)
            assert result.returncode != 0 and result.stdout.strip()==line, (mode,result.returncode,result.stdout,result.stderr)
        print('JOURNEY timer '+name+': TMU0 underflow interrupt (IPRA level 8, INTEVT 0x400, VBR+0x600, RTE return) passed; wrong-vector, wrong-expected-value and missing-output each failed with their own reason')

    def compiled_case(directory, name, selected):
        if compiled is None:
            return
        candidates = list(directory.rglob('compiled-consumer.exe' if os.name == 'nt' else 'compiled-consumer'))
        assert len(candidates) == 1
        image = work / (name + '-compiled.bin')
        shutil.copyfile(compiled_root / 'guest/guest.bin', image)
        assert compiled.sha(image,65536) == compiled_data['image']['sha256']
        image.chmod(0o444)
        result = run([candidates[0],image,str(compiled_data['image']['bytes']),'positive'])
        assert result.stdout.startswith('PASS: compiled_guest neutral=') and 'pressed=' in result.stdout
        core_sources = runpy.run_path(str(root / 'tools/verification.py'))['core_source_paths'](root)
        compiled.write(compiled_root / ('consumer-'+name+'.json'), {
            'executable':str(candidates[0]),'image':str(image),'core_identity':identity,
            'compiler':compiler,'prefix':str(selected),
            'executable_sha256':compiled.sha(candidates[0],256*1024*1024),
            'core_sources':{p:compiled.sha(root/p) for p in core_sources}})
        print('JOURNEY compiled '+name+': '+result.stdout.strip())
        if interactive is not None:
            choices=list(directory.rglob('interactive-consumer.exe' if os.name=='nt' else 'interactive-consumer'))
            assert len(choices)==1
            result=run([choices[0],interactive_root/'guest/guest.bin',str(interactive_data['image']['bytes'])])
            interactive.validate_report(result,interactive_data['image']['bytes'],identity)
            compiled.write(interactive_root/('consumer-'+name+'.json'),{
                'executable':str(choices[0]),'core_identity':identity,
                'executable_sha256':compiled.sha(choices[0],256*1024*1024),
                'core_sources':{p:compiled.sha(root/p) for p in core_sources}})
            print('JOURNEY interactive '+name+': completed polls, reset, isolation, refusal and canaries')
        if paced is not None:
            choices=list(directory.rglob('paced-consumer.exe' if os.name=='nt' else 'paced-consumer'))
            assert len(choices)==1
            result=run([choices[0],paced_root/'guest/guest.bin',str(paced_data['image']['bytes'])])
            paced.validate_report(result,paced_data['image']['bytes'],identity)
            compiled.write(paced_root/('consumer-'+name+'.json'),{
                'executable':str(choices[0]),'core_identity':identity,
                'executable_sha256':compiled.sha(choices[0],256*1024*1024),
                'core_sources':{p:compiled.sha(root/p) for p in core_sources}})
            print('JOURNEY paced '+name+': timer-paced guest ticks drawn and compared pixel by pixel through the public SDK')
        if float_guest is not None:
            choices=list(directory.rglob('float-consumer.exe' if os.name=='nt' else 'float-consumer'))
            assert len(choices)==1
            image=float_root/'guest/guest.bin'
            result=run([choices[0],image,str(float_data['image']['bytes'])])
            float_guest.validate_report(result,float_data['image']['bytes'],identity)
            for mode in ('wrong-ulp','wrong-rounding'):
                control=run([choices[0],image,str(float_data['image']['bytes']),mode],check=False)
                assert control.returncode==77 and control.stderr.startswith('semantic_mismatch:') and not control.stdout,(mode,control.returncode,control.stdout,control.stderr)
            for mode in float_guest.DETERMINISM:
                float_guest.validate_determinism(run([choices[0],image,str(float_data['image']['bytes']),mode]),mode,float_data['image']['bytes'],identity)
            compiled.write(float_root/('consumer-'+name+'.json'),{
                'executable':str(choices[0]),'core_identity':identity,
                'executable_sha256':compiled.sha(choices[0],256*1024*1024),
                'core_sources':{p:compiled.sha(root/p) for p in core_sources}})
            print('JOURNEY float '+name+': float guest results and four tiles equal the literals pixel by pixel; wrong-ulp and wrong-rounding each failed with semantic_mismatch')

        if video is not None:
            choices=list(directory.rglob('video-consumer.exe' if os.name=='nt' else 'video-consumer'))
            assert len(choices)==1
            frame=work/(name+'-video-frame.bin')
            result=run([choices[0],video_root/'guest/guest.bin',str(video_data['image']['bytes']),frame]+video.consumer_args(video_data))
            video.validate_report(result,video_data['image']['bytes'],identity,video_data)
            assert frame.stat().st_size==153600
            compiled.write(video_root/('consumer-'+name+'.json'),{
                'executable':str(choices[0]),'core_identity':identity,
                'executable_sha256':compiled.sha(choices[0],256*1024*1024),
                'core_sources':{p:compiled.sha(root/p) for p in core_sources}})
            print('JOURNEY video '+name+': level-6 frame-count guest, event code, timer counter and every pixel of frame 3 compared through the public SDK')

    require_disc(prefix)
    installed,_ = configure(prefix,'installed',identity)
    result = run([build_consumer(installed)])
    assert 'PASS: independent installed consumer;' in result.stdout
    print('JOURNEY installed: public lifecycle/copies/reset/isolation passed')
    system_case(installed,'installed')
    timer_case(installed,'installed')
    disc_case(installed,'installed',prefix)
    compiled_case(installed,'installed',prefix)
    relocated = work / 'relocated-sdk'
    shutil.copytree(prefix,relocated)
    prefix.rename(work / 'hidden-original-sdk')
    assert not prefix.exists()
    for path in relocated.rglob('*.cmake'):
        text = path.read_text()
        assert str(root) not in text and str(build) not in text and str(prefix) not in text, 'Source/original-prefix path in installed metadata'
    require_disc(relocated)
    moved,_ = configure(relocated,'relocated',identity)
    result = run([build_consumer(moved)])
    assert 'PASS: independent installed consumer;' in result.stdout
    print('JOURNEY relocated: full lifecycle passed with original prefix hidden')
    system_case(moved,'relocated')
    timer_case(moved,'relocated')
    disc_controls(disc_case(moved,'relocated',relocated), relocated, moved)
    compiled_case(moved,'relocated',relocated)

    altered = 'X'+identity[1:]
    _, stale = configure(relocated,'stale',altered,check=False)
    assert stale.returncode > 0 and 'Dreamblast package identity mismatch' in stale.stderr, (stale.returncode,stale.stdout,stale.stderr)
    print('CONTROL stale-metadata: exact configure identity refusal')

    foreign = work / 'foreign-sdk'
    shutil.copytree(relocated,foreign)
    archives = [p for p in foreign.rglob('*') if p.name in ('libdreamblast_core.a','dreamblast_core.lib')]
    assert len(archives)==1
    payload = archives[0].read_bytes()
    original, replacement = identity.encode('ascii'), altered.encode('ascii')
    assert len(original)==len(replacement) and payload.count(original)>=1
    changed = payload.replace(original,replacement)
    assert len(changed)==len(payload) and hashlib.sha256(changed).digest()!=hashlib.sha256(payload).digest()
    archives[0].write_bytes(changed)
    mismatch,_ = configure(foreign,'foreign',identity)
    executable = build_consumer(mismatch)  # Link must succeed; no generic error satisfies control.
    result = run([executable],check=False)
    assert result.returncode==73 and result.stderr.strip()=='Dreamblast runtime identity mismatch', (result.returncode,result.stdout,result.stderr)
    assert 'PASS:' not in result.stdout
    print('CONTROL foreign-archive: link succeeded then exact native identity refusal')
    if compiled is not None:
        compiled.write(compiled_root/'package-controls.json',{'core_identity':identity,
            'stale_metadata':{'exit_code':stale.returncode,'observed':'Dreamblast package identity mismatch' in stale.stderr,
                              'stage':'configure','stdout':stale.stdout[-4096:],'stderr':stale.stderr[-4096:]},
            'foreign_archive':{'exit_code':result.returncode,'observed':result.stderr.strip()=='Dreamblast runtime identity mismatch',
                               'stage':'linked-runtime','stdout':result.stdout,'stderr':result.stderr}})
        # Retain only the latest independently rebuilt journey for this config.
        # Other configurations keep their own evidence; remove only marked work.
        for previous in (compiled_root/'consumers').iterdir():
            marker=previous/'.compiled-work-owner.json'
            if previous!=work and not previous.is_symlink() and previous.is_dir() and marker.is_file():
                if compiled.strict(marker)=={'schema':1,'configuration':config}:
                    shutil.rmtree(previous)
print('PASS: installed_consumer fresh/relocated lifecycle and both identity controls executed')
