#!/usr/bin/env python3
"""Build/admit one reviewed original C guest; never bootstrap implicitly."""
import argparse
import contextlib
import hashlib
import json
import math
import os
from pathlib import Path
import re
import runpy
import selectors
import signal
import stat
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
kill_owned_group = runpy.run_path(str(ROOT / 'tools/verification.py'))['kill_owned_group']
FIXTURE = ROOT / 'tests/fixtures/sh4/compiled.json'
SOURCE = ROOT / 'tests/fixtures/sh4/compiled.c'
LINKER = ROOT / 'tests/fixtures/sh4/compiled.ld'
SOURCES = ('tests/fixtures/sh4/compiled.c', 'tests/fixtures/sh4/compiled.ld', 'tests/consumer/compiled.c')
RECIPES = ('tools/compiled_artifact.py', 'tools/compiled_guest.py', 'tools/sh4-toolchain.json')
TOOLS = ('gcc', 'ld', 'as', 'objcopy', 'objdump', 'nm', 'readelf')
FLAGS = ['-std=c17','-m4-nofpu','-ml','-ffreestanding','-fno-builtin',
         '-fno-common','-fno-stack-protector','-fno-pic','-fno-pie',
         '-fno-unwind-tables','-fno-asynchronous-unwind-tables','-Os']
RIGHTS = {'code':'original-local-authorized','assets':'none','runtime':'none-linked',
          'generated_binary':'original-local-authorized',
          'redistribution':'not-authorized-pending-owner-decision'}
FILES = ('guest.elf','guest.bin','guest.map','guest.dis','guest.sections','guest.symbols')

class Refusal(ValueError):
    pass

def bounded(path, maximum):
    path = Path(path)
    try:
        fd = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    except OSError as error:
        raise Refusal('missing_artifact: ' + path.name) from error
    with os.fdopen(fd, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal('invalid_metadata: non-regular input')
        data = stream.read(maximum + 1)
    if len(data) > maximum:
        raise Refusal('invalid_metadata: byte bound')
    return data

def sha(path, maximum=16*1024*1024):
    return hashlib.sha256(bounded(path, maximum)).hexdigest()

def strict(path):
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result: raise Refusal('invalid_metadata: duplicate key')
            result[key] = value
        return result
    try:
        return json.loads(bounded(path,65536).decode('utf-8'), object_pairs_hook=pairs,
                          parse_constant=lambda _: (_ for _ in ()).throw(Refusal('invalid_metadata: number')))
    except (UnicodeError, json.JSONDecodeError) as error:
        raise Refusal('invalid_metadata: JSON') from error

def exact_keys(value, keys):
    if not isinstance(value,dict) or set(value) != set(keys):
        raise Refusal('invalid_metadata: key inventory')

def output_path(path):
    path=Path(path)
    if path.exists() or path.is_symlink():
        info=path.lstat()
        if not stat.S_ISREG(info.st_mode) or info.st_nlink!=1:
            raise Refusal('invalid_metadata: guest output must be an owned regular file')
    return path

def write(path, value):
    path=output_path(path)
    descriptor,temporary=tempfile.mkstemp(prefix='.report-',dir=path.parent)
    try:
        with os.fdopen(descriptor,'w') as stream:
            stream.write(json.dumps(value,indent=2,sort_keys=True)+'\n')
        os.replace(temporary,path)
    finally:
        Path(temporary).unlink(missing_ok=True)

@contextlib.contextmanager
def staged_output(root):
    destination=root/'guest'
    if destination.is_symlink(): raise Refusal('invalid_metadata: guest directory link')
    destination.mkdir(exist_ok=True)
    for name in (*FILES,'manifest.json'): output_path(destination/name)
    with tempfile.TemporaryDirectory(prefix='.guest-build-',dir=root) as temporary:
        stage=Path(temporary)
        yield stage
        for name in (*FILES,'manifest.json'): (stage/name).replace(destination/name)

def workspace(scratch):
    supplied = Path(scratch)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    if candidate.is_symlink() or candidate.resolve().parent != ROOT or not candidate.name.startswith('build'):
        raise Refusal('invalid_metadata: scratch containment')
    candidate = candidate.resolve()
    if not (candidate / '.dreamblast-bootstrap-root.json').is_file():
        raise Refusal('invalid_metadata: missing bootstrap owner')
    return candidate

def execute(argv, timeout=30, pass_fds=()):
    process=None
    try:
        process = subprocess.Popen([str(x) for x in argv],cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.PIPE,
                                   start_new_session=True,pass_fds=pass_fds)
        try:
            deadline=time.monotonic()+timeout
            output={process.stdout:bytearray(),process.stderr:bytearray()}
            count=0
            with selectors.DefaultSelector() as selector:
                for pipe in output:
                    os.set_blocking(pipe.fileno(),False);selector.register(pipe,selectors.EVENT_READ)
                while selector.get_map():
                    remaining=deadline-time.monotonic()
                    if remaining<=0: raise Refusal('timeout')
                    for key,_ in selector.select(min(remaining,0.05)):
                        data=os.read(key.fileobj.fileno(),8192)
                        if not data: selector.unregister(key.fileobj);continue
                        count+=len(data)
                        if count>1024*1024: raise Refusal('harness_error: output bound')
                        output[key.fileobj].extend(data)
            process.wait(timeout=max(0.001,deadline-time.monotonic()))
            stdout=output[process.stdout].decode('utf-8',errors='replace')
            stderr=output[process.stderr].decode('utf-8',errors='replace')
        except BaseException:
            kill_owned_group(process)
            process.wait(timeout=5)
            raise
        result = subprocess.CompletedProcess(argv,process.returncode,stdout,stderr)
    except subprocess.TimeoutExpired as error:
        raise Refusal('timeout') from error
    except OSError as error:
        raise Refusal('harness_error: child start') from error
    finally:
        if process is not None:
            process.stdout.close();process.stderr.close()
    return result

def checked(argv, timeout=30):
    result=execute(argv,timeout)
    if result.returncode != 0:
        raise Refusal('harness_error: '+result.stderr[-2000:])
    return result.stdout

def fixture():
    value = strict(FIXTURE)
    exact_keys(value,('schema','fixture_id','profile','source_sha256','image','oracle','rights','reference','instruction_evidence'))
    if type(value['schema']) is not int or value['schema']!=1 or value['fixture_id']!='dreamblast-original-compiled-c-v1':
        raise Refusal('invalid_metadata: fixture schema')
    if value['profile']!='dreamcast-direct-load-scene' or value['rights']!=RIGHTS:
        raise Refusal('invalid_metadata: profile/rights')
    if value['source_sha256']!={p:sha(ROOT/p,1024*1024) for p in SOURCES}:
        raise Refusal('identity_mismatch: original source')
    return value

def tool_paths(root):
    paths={}
    for name in TOOLS:
        path=root/'prefix/bin'/('sh-elf-'+name)
        # Installed GNU tools are regular files (or contained installer links).
        real=path.resolve()
        if not real.is_relative_to(root/'prefix'):
            raise Refusal('identity_mismatch: external tool')
        paths[name]=real
    version=strict(ROOT/'tools/sh4-toolchain.json')['archives']['gcc']['version']
    cc1=(root/'prefix/libexec/gcc/sh-elf'/version/'cc1').resolve()
    if not cc1.is_relative_to(root/'prefix'): raise Refusal('identity_mismatch: cc1 path')
    paths['cc1']=cc1
    return paths

def installed_hashes(root):
    return {name:sha(path,512*1024*1024) for name,path in tool_paths(root).items()}

def installed_tools(root, timeout=30):
    result={name:{'sha256':value} for name,value in installed_hashes(root).items()}
    for name,path in tool_paths(root).items():
        if name!='cc1': result[name]['version']=checked([path,'--version'],timeout).splitlines()[0]
    return result

def attest_tools(root,timeout=30):
    """Current verification against retained products, not retrospective hashes."""
    record=strict(root/'bootstrap.json');lock=strict(ROOT/'tools/sh4-toolchain.json')
    if record.get('status')!='complete' or record.get('lock_sha256')!=sha(ROOT/'tools/sh4-toolchain.json'):
        raise Refusal('identity_mismatch: bootstrap source/configuration')
    helpers=runpy.run_path(str(ROOT/'tools/compiled_guest.py'))
    helpers['validate_lock'](lock)
    sources=strict(root/'sources/.verified-sources.json')
    validated_sources={}
    for component in ('binutils','gcc'):
        spec=lock['archives'][component];source=sources[component]
        if record['pins'][component]!={'url':spec['metadata_url'],'filename':spec['filename'],
            'algorithm':spec['checksum_algorithm'],'digest':spec['checksum'],'verified':True}:
            raise Refusal('identity_mismatch: official bootstrap pin')
        source_path=root/'sources'/source['path']
        if source_path.is_symlink() or source_path.resolve().parent!=root/'sources':
            raise Refusal('identity_mismatch: source containment')
        extractions=record.get('extractions',[])
        matching=[entry for entry in extractions if isinstance(entry,dict) and entry.get('archive')==spec['filename']]
        expected_extraction={'archive':spec['filename'],'expanded_bytes':source['expanded_bytes'],
            'source_path':str(source_path.relative_to(ROOT)),'source_tree_sha256':source['tree_sha256'],
            'digest_verified':True}
        if len(extractions)!=2 or len(matching)!=1 or matching[0]!=expected_extraction or matching[0].get('digest_verified') is not True:
            raise Refusal('identity_mismatch: retained bootstrap extraction')
        if (type(source['expanded_bytes']) is not int or source['expanded_bytes']<0 or
                source['expanded_bytes']>spec['max_expanded_bytes']):
            raise Refusal('invalid_metadata: source expanded size')
        if source['archive_sha256']!=spec['checksum']:
            raise Refusal('identity_mismatch: retained source')
        validated_sources[component]=(source_path,source['tree_sha256'])
        substitutions={'{prefix}':str(root/'prefix'),'{gmp}':record['host']['gmp']['prefix'],
                       '{mpfr}':record['host']['mpfr']['prefix'],'{mpc}':record['host']['mpc']['prefix']}
        configure=[str(source_path/'configure')]
        for flag in lock['configure'][component]:
            for key,value in substitutions.items(): flag=flag.replace(key,value)
            configure.append(flag)
        required={component+'-configure':configure}
        required.update({component+'-make-'+target:['make','-j2',target] for target in lock['configure'][component+'_build_targets']})
        for name,argv in required.items():
            expected_identity={'lock_sha256':record['lock_sha256'],'source_archive_sha256':spec['checksum'],
                               'source_tree_sha256':source['tree_sha256']}
            if not any(s.get('name')==name and s.get('exit_code')==0 and s.get('argv')==argv and
                       s.get('cwd')==str((root/'build'/component).relative_to(ROOT)) and
                       ('identity' not in s or s['identity']==expected_identity) for s in record['stages']):
                raise Refusal('identity_mismatch: successful build configuration')

    # Validate both components' bounded metadata and successful stage identities
    # before hashing either large source tree. This keeps a malformed GCC record
    # from paying the Binutils content-scan cost while retaining full checks on
    # every metadata-valid attestation.
    for component in ('binutils','gcc'):
        source_path,expected_digest=validated_sources[component]
        if helpers['source_tree_digest'](source_path)!=expected_digest:
            raise Refusal('identity_mismatch: retained source')
    hashes=installed_hashes(root)
    products={'as':'binutils/gas/as-new','ld':'binutils/ld/ld-new','gcc':'gcc/gcc/xgcc',
              'objcopy':'binutils/binutils/objcopy','objdump':'binutils/binutils/objdump',
              'nm':'binutils/binutils/nm-new','readelf':'binutils/binutils/readelf','cc1':'gcc/gcc/cc1'}
    for name,path in products.items():
        if hashes[name]!=sha(root/'build'/path,512*1024*1024):
            raise Refusal('identity_mismatch: installed tool differs from retained build product: '+name)
    tools=installed_tools(root,timeout)
    for name in products:
        if name in record['tools'] and tools[name]['version']!=record['tools'][name]['version']:
            raise Refusal('identity_mismatch: bootstrap tool version')
        if name!='cc1':
            version=lock['archives']['gcc' if name=='gcc' else 'binutils']['version']
            if re.search(r'\b'+re.escape(version)+r'(?:\.|\s|$)',tools[name]['version']) is None:
                raise Refusal('identity_mismatch: locked tool version')
    attestation={'schema':1,'method':'current-retained-build-products','bootstrap_sha256':sha(root/'bootstrap.json'),
        'lock_sha256':sha(ROOT/'tools/sh4-toolchain.json'),'source_records_sha256':sha(root/'sources/.verified-sources.json'),
        'tools':tools,'attested_unix':time.time()}
    write(root/'toolchain-attestation.json',attestation)
    return tools

def tool_id(root, timeout=30):
    attestation=strict(root/'toolchain-attestation.json')
    exact_keys(attestation,('schema','method','bootstrap_sha256','lock_sha256','source_records_sha256','tools','attested_unix'))
    if type(attestation['schema']) is not int or attestation['schema']!=1 or attestation['method']!='current-retained-build-products':
        raise Refusal('identity_mismatch: toolchain attestation')
    if attestation['bootstrap_sha256']!=sha(root/'bootstrap.json') or attestation['lock_sha256']!=sha(ROOT/'tools/sh4-toolchain.json') or attestation['source_records_sha256']!=sha(root/'sources/.verified-sources.json'):
        raise Refusal('identity_mismatch: attested bootstrap/source/configuration')
    if installed_hashes(root)!={name:value['sha256'] for name,value in attestation['tools'].items()}:
        raise Refusal('identity_mismatch: tool substitution')
    current=installed_tools(root,timeout)
    if current!=attestation['tools']: raise Refusal('identity_mismatch: tool substitution')
    return current

def build(root,timeout=60):
    with staged_output(root) as destination: build_stage(root,destination,timeout)
    data=admit(root,root/'guest/manifest.json',timeout)
    print('PASS: original compiled C build; bytes='+str(data['image']['bytes']))
    return data

def build_stage(root,destination,timeout):
    admitted=fixture()
    bootstrap=strict(root/'bootstrap.json')
    if bootstrap.get('status')!='complete':
        raise Refusal('missing_artifact: qualified toolchain')
    if bootstrap.get('lock_sha256')!=sha(ROOT/'tools/sh4-toolchain.json'):
        raise Refusal('identity_mismatch: toolchain lock')
    tools=root/'prefix/bin'
    attested_tools=tool_id(root,timeout)
    before=time.perf_counter()
    command=[tools/'sh-elf-gcc',*FLAGS,'-nostdlib','-nostartfiles','-nodefaultlibs',
             '-Wl,--no-undefined','-Wl,-T,'+str(LINKER),'-Wl,-Map,'+str(destination/'guest.map'),
             SOURCE,'-o',destination/'guest.elf']
    checked(command,timeout)
    checked([tools/'sh-elf-objcopy','-O','binary',destination/'guest.elf',destination/'guest.bin'],timeout)
    (destination/'guest.dis').write_text(checked([tools/'sh-elf-objdump','-d',destination/'guest.elf'],timeout))
    (destination/'guest.sections').write_text(checked([tools/'sh-elf-readelf','-SW',destination/'guest.elf'],timeout))
    symbols=checked([tools/'sh-elf-nm','-n',destination/'guest.elf'],timeout)
    (destination/'guest.symbols').write_text(symbols)
    if checked([tools/'sh-elf-nm','-u',destination/'guest.elf'],timeout).strip():
        raise Refusal('invalid_metadata: undefined symbols')
    image=bounded(destination/'guest.bin',65536)
    if len(image)!=admitted['image']['bytes'] or hashlib.sha256(image).hexdigest()!=admitted['image']['sha256']:
        raise Refusal('identity_mismatch: compiled output differs from reviewed image')
    expected={'__image_start':0x8c010000,'_guest_entry':0x8c010000,
              '__image_end':0x8c010000+len(image),'__bss_start':0x8c020000,'__bss_end':0x8c020000}
    actual={m.group(2):int(m.group(1),16) for m in re.finditer(r'^([0-9a-fA-F]+)\s+\w\s+(\S+)\s*$',symbols,re.M)}
    if any(actual.get(k)!=v for k,v in expected.items()): raise Refusal('invalid_metadata: link bounds')
    data={'schema':1,'fixture_sha256':sha(FIXTURE),'sources':admitted['source_sha256'],
          'recipes':{p:sha(ROOT/p) for p in RECIPES},'profile':admitted['profile'],
          'image':admitted['image'],'rights':RIGHTS,'flags':FLAGS,'runtime_objects':[],
          'toolchain_lock_sha256':sha(ROOT/'tools/sh4-toolchain.json'),'tools':tool_id(root,timeout),
          'artifacts':{name:sha(destination/name) for name in FILES},
          'symbols':expected,'build_seconds':round(time.perf_counter()-before,6)}
    if data['tools']!=attested_tools: raise Refusal('identity_mismatch: tools changed during build')
    write(destination/'manifest.json',data)

def admit(root, manifest,timeout=30):
    reviewed=fixture()
    manifest=Path(manifest)
    if manifest.is_symlink() or manifest.resolve().parent != root/'guest':
        raise Refusal('invalid_metadata: manifest containment')
    data=strict(manifest)
    exact_keys(data,('schema','fixture_sha256','sources','recipes','profile','image','rights','flags',
                     'runtime_objects','toolchain_lock_sha256','tools','artifacts','symbols','build_seconds'))
    if type(data['schema']) is not int or data['schema']!=1 or data['profile']!=reviewed['profile']:
        raise Refusal('invalid_metadata: schema/profile')
    if data['fixture_sha256']!=sha(FIXTURE) or data['sources']!=reviewed['source_sha256']:
        raise Refusal('identity_mismatch: fixture')
    if data['recipes']!={p:sha(ROOT/p) for p in RECIPES} or data['flags']!=FLAGS:
        raise Refusal('identity_mismatch: recipe')
    if data['image']!=reviewed['image'] or data['rights']!=RIGHTS or data['runtime_objects']!=[]:
        raise Refusal('invalid_metadata: image/rights/runtime')
    if type(data['build_seconds']) not in (int,float) or not math.isfinite(data['build_seconds']) or data['build_seconds']<0:
        raise Refusal('invalid_metadata: build measurement')
    expected_symbols={'__image_start':0x8c010000,'_guest_entry':0x8c010000,
        '__image_end':0x8c010000+reviewed['image']['bytes'],'__bss_start':0x8c020000,'__bss_end':0x8c020000}
    if data['symbols']!=expected_symbols or any(type(v) is not int for v in data['symbols'].values()):
        raise Refusal('invalid_metadata: symbols')
    if data['toolchain_lock_sha256']!=sha(ROOT/'tools/sh4-toolchain.json') or data['tools']!=tool_id(root,timeout):
        raise Refusal('identity_mismatch: toolchain')
    if data['artifacts']!={name:sha(root/'guest'/name,65536 if name=='guest.bin' else 16*1024*1024) for name in FILES}:
        raise Refusal('identity_mismatch: artifact')
    if sha(root/'guest/guest.bin',65536)!=reviewed['image']['sha256']:
        raise Refusal('identity_mismatch: reviewed binary')
    return data

def classify(result):
    if result.returncode==0:
        if not result.stdout.strip(): return 'missing_output'
        if result.stderr or not re.fullmatch(r'PASS: compiled_guest neutral=\d+ pressed=\d+ bytes=172\n',result.stdout):
            return 'harness_error'
        work=[int(n) for n in re.findall(r'(?:neutral|pressed)=(\d+)',result.stdout)]
        return 'passed' if len(work)==2 and all(0<n<=65536 for n in work) else 'semantic_mismatch'
    if result.returncode==73 and result.stderr.strip()=='Dreamblast runtime identity mismatch': return 'identity_mismatch'
    for code,reason in ((75,'unsupported_instruction'),(77,'semantic_mismatch'),(74,'missing_artifact'),(74,'missing_output')):
        if result.returncode==code and result.stderr.startswith(reason): return reason
    return 'harness_error'

def verify(root, controls=False, identity=None,timeout=60):
    data=admit(root,root/'guest/manifest.json',timeout)
    report={'schema':1,'manifest_sha256':sha(root/'guest/manifest.json'),'image_sha256':data['image']['sha256'],
            'cases':[],'status':'running'}
    try:
        for name in ('installed','relocated'):
            record=strict(root/('consumer-'+name+'.json'))
            exact_keys(record,('executable','image','core_identity','compiler','prefix','core_sources','executable_sha256'))
            core_sources=runpy.run_path(str(ROOT/'tools/verification.py'))['core_source_paths'](ROOT)
            if record['core_sources']!={p:sha(ROOT/p) for p in core_sources}:
                raise Refusal('identity_mismatch: stale Core source')
            if identity is not None and record['core_identity']!=identity:
                raise Refusal('identity_mismatch: current Core configuration')
            executable=Path(record['executable'])
            if not executable.resolve().is_relative_to(root): raise Refusal('invalid_metadata: consumer path')
            if sha(executable,256*1024*1024)!=record['executable_sha256']:
                raise Refusal('identity_mismatch: consumer executable')
            args=[executable,root/'guest/guest.bin',str(data['image']['bytes'])]
            before=time.perf_counter()
            result=execute([*args,'positive'],timeout)
            observed=classify(result)
            if observed!='passed': raise Refusal(observed+': '+result.stderr)
            report['cases'].append({'name':name,'status':'passed','stdout':result.stdout,
                'stderr':result.stderr,'exit_code':result.returncode,'core_identity':record['core_identity'],
                'seconds':time.perf_counter()-before})
            if controls:
                for mode,code,reason in (('wrong-pixel',77,'semantic_mismatch'),('unsupported',75,'unsupported_instruction')):
                    bad=execute([*args,mode],timeout)
                    if bad.returncode!=code or classify(bad)!=reason or 'PASS:' in bad.stdout:
                        raise Refusal('harness_error: negative control '+mode)
                    report['cases'].append({'name':name+'-'+mode,'status':'expected_failure',
                        'exit_code':bad.returncode,'stdout':bad.stdout,'stderr':bad.stderr})
        if controls:
            package=strict(root/'package-controls.json')
            exact_keys(package,('core_identity','stale_metadata','foreign_archive'))
            if identity is not None and package['core_identity']!=identity: raise Refusal('identity_mismatch: package control')
            for name,expected_code in (('stale_metadata',1),('foreign_archive',73)):
                item=package[name]
                if type(item.get('exit_code')) is not int or item['exit_code']!=expected_code or not item.get('observed'):
                    raise Refusal('harness_error: package identity control')
                report['cases'].append({'name':name,'status':'expected_failure',**item})
            missing=execute([executable,root/'guest/absent.bin',str(data['image']['bytes']),'positive'],timeout)
            if classify(missing)!='missing_artifact': raise Refusal('harness_error: missing artifact control')
            report['cases'].append({'name':'missing_artifact','status':'expected_failure','exit_code':missing.returncode,
                                    'stderr':missing.stderr,'stage':'consumer'})
            empty=execute([sys.executable,'-I','-c','pass'],timeout)
            if classify(empty)!='missing_output': raise Refusal('harness_error: missing output control')
            report['cases'].append({'name':'missing_output','status':'expected_failure','exit_code':empty.returncode,
                                    'stdout':empty.stdout,'stage':'controlled-child'})
            for name,command,child_timeout in (
                ('timeout',[sys.executable,'-I','-c','import time;time.sleep(10)'],0.1),
                ('harness_error',[root/'absent-command'],1)):
                try: execute(command,min(timeout,child_timeout))
                except Refusal as error:
                    if not str(error).startswith(name): raise
                    report['cases'].append({'name':name,'status':'expected_failure','detail':str(error),'stage':'controlled-child'})
                else: raise Refusal('harness_error: '+name+' control passed')
            expected={'installed','relocated','installed-wrong-pixel','installed-unsupported',
                      'relocated-wrong-pixel','relocated-unsupported','stale_metadata','foreign_archive',
                      'missing_artifact','missing_output','timeout','harness_error'}
            if {c['name'] for c in report['cases']}!=expected or len(report['cases'])!=len(expected):
                raise Refusal('missing_output: required case inventory')
        report['status']='passed'
    except BaseException as error:
        report['status']='failed';report['failure']=str(error)
        raise
    finally:
        write(root/('compiled-controls.json' if controls else 'compiled-positive.json'),report)
    print('PASS: compiled guest '+('controls' if controls else 'positive')+'; installed and relocated')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=('attest-tools','build','admit','verify-positive','verify-controls'))
    parser.add_argument('--scratch',default='build-phase9')
    parser.add_argument('--timeout',type=int,default=60)
    parser.add_argument('--identity-file',type=Path)
    args=parser.parse_args()
    if not 1<=args.timeout<=60: parser.error('timeout must be 1..60 seconds')
    try:
        root=workspace(args.scratch)
        if args.action=='attest-tools': attest_tools(root,args.timeout);print('PASS: current toolchain attestation against retained successful build products')
        elif args.action=='build': build(root,args.timeout)
        elif args.action=='admit': admit(root,root/'guest/manifest.json',args.timeout);print('PASS: compiled admission')
        else: verify(root,args.action=='verify-controls',
                     bounded(args.identity_file,256).decode('ascii').strip() if args.identity_file else None,args.timeout)
    except (Refusal,OSError,KeyError,TypeError) as error:
        print(str(error),file=sys.stderr);return 1
    return 0

if __name__=='__main__': raise SystemExit(main())
