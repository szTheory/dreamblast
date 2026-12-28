"""Two actual public-API batch shapes; reject wrong work/state/measurement reports."""
import copy
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
if not __debug__: raise RuntimeError('Assertions must be enabled')
root=Path(__file__).resolve().parent.parent
measure=runpy.run_path(str(root/'tools/measure.py'))
metadata=json.loads(Path(sys.argv[1]).read_text())
header_revision=runpy.run_path(str(root/'tools/verification.py'))['header_api_revision']()
header_text=(root/'include/dreamblast/dreamblast.h').read_text()
seven=header_text.replace('DB_API_REVISION UINT32_C(%d)'%header_revision,'DB_API_REVISION UINT32_C(%d)'%(header_revision+1),1)
assert runpy.run_path(str(root/'tools/verification.py'))['header_api_revision'](seven)==header_revision+1
identity=Path(sys.argv[2]).read_text().strip()
core_inputs_file=Path(sys.argv[3])
for chunk in (1000000,1000):
    sample=measure['one_sample'](metadata['benchmark'],identity,chunk)
    assert sample['benchmark']['api_revision']==header_revision, 'fresh benchmark must report the header revision'
    for field,value in [('pc',0),('retired',0),('calls',0),('build_identity','foreign'),
                        ('profile','foreign-profile'),('schema',True),('api_revision',5),('api_revision',4),
                        ('api_revision',3),('api_revision',True)]:
        wrong=copy.deepcopy(sample);wrong['benchmark'][field]=value
        try: measure['validate_sample'](wrong,identity,chunk)
        except (ValueError,KeyError,TypeError): pass
        else: raise RuntimeError('Wrong benchmark report accepted: '+field)
    # Revision-7 control: a header text at revision 7 makes a fresh revision-7 report current and a revision-6 one stale.
    expected7=runpy.run_path(str(root/'tools/verification.py'))['header_api_revision'](seven)
    fresh=copy.deepcopy(sample);fresh['benchmark']['api_revision']=header_revision+1
    measure['validate_sample'](fresh,identity,chunk,expected7)
    for stale_revision in (header_revision,):
        stale=copy.deepcopy(sample);stale['benchmark']['api_revision']=stale_revision
        try: measure['validate_sample'](stale,identity,chunk,expected7)
        except (ValueError,KeyError,TypeError): pass
        else: raise RuntimeError('Stale revision accepted against a revision-7 header')
    for field in ('peak_rss','process_seconds'):
        wrong=copy.deepcopy(sample);wrong.pop(field)
        try: measure['validate_sample'](wrong,identity,chunk)
        except (ValueError,KeyError,TypeError): pass
        else: raise RuntimeError('Missing measurement field accepted')
with tempfile.TemporaryDirectory() as directory:
    inputs=Path(directory);(inputs/'tools').mkdir()
    verifier=inputs/'tools/verification.py';verifier.write_text('first evidence source')
    first=measure['verification_source_hashes'](inputs)
    assert 'verification_source:tools/verification.py' in first
    check={'outcome':'passed','build_identity':identity,'artifacts':first}
    measure['validate_check'](check,identity,first)
    verifier.write_text('changed evidence source')
    changed=measure['verification_source_hashes'](inputs)
    try: measure['validate_check'](check,identity,changed)
    except ValueError: pass
    else: raise RuntimeError('Changed evidence source accepted stale passing check')
    (inputs/'tests/consumer').mkdir(parents=True)
    recipe=inputs/'tests/consumer/CMakeLists.txt';recipe.write_text('original consumer recipe')
    first=measure['verification_source_hashes'](inputs)
    assert 'verification_source:tests/consumer/CMakeLists.txt' in first
    check['artifacts']=first
    recipe.write_text('changed consumer recipe')
    try: measure['validate_check'](check,identity,measure['verification_source_hashes'](inputs))
    except ValueError: pass
    else: raise RuntimeError('Changed consumer recipe accepted stale passing check')

def core_list_accepted(listed,source_root):
    """The derived Core source list must equal the list CMake builds its identity from, in order."""
    return list(listed)==verification['core_source_paths'](source_root)
verification=runpy.run_path(str(root/'tools/verification.py'))
derived=verification['core_source_paths'](root)
assert all((root/path).is_file() for path in derived)
built=core_inputs_file.read_text().splitlines()
assert core_list_accepted(built,root), 'Core source list differs from the list CMake builds identity from'
print('CONTROL core-list-equals-cmake held')
for index in range(len(built)):
    assert not core_list_accepted(built[:index]+built[index+1:],root), 'shortened Core source list accepted'
print('CONTROL core-list-missing-entry rejected')
def identity_of(source,build):
    subprocess.run([shutil.which('cmake') or 'cmake','-S',str(source),'-B',str(build),'-DBUILD_TESTING=OFF'],check=True,capture_output=True,timeout=40)
    return (build/'identity-Release.txt').read_text().strip()
with tempfile.TemporaryDirectory() as directory:
    copy=Path(directory)/'source'
    copy.mkdir()
    ignore=shutil.ignore_patterns('__pycache__','*.pyc','.DS_Store')
    shutil.copy2(root/'CMakeLists.txt',copy/'CMakeLists.txt')
    for name in ('cmake','include','src','tools','loader','disc'):
        shutil.copytree(root/name,copy/name,ignore=ignore)
    seen=identity_of(copy,Path(directory)/'build')
    sources=[path for path in derived if path.startswith(('src/','include/','loader/','disc/'))]
    assert len(sources)>=3
    for path in sources:
        target=copy/path;original=target.read_bytes()
        target.write_bytes(original+b'\n')
        changed=identity_of(copy,Path(directory)/'build')
        target.write_bytes(original)
        assert changed!=seen, 'one-byte source change kept the build identity: '+path
        assert identity_of(copy,Path(directory)/'build')==seen, 'restored source changed the build identity'
print('CONTROL core-identity-per-source-change detected')
import importlib.util
def load(name,relative):
    spec=importlib.util.spec_from_file_location(name,root/relative)
    value=importlib.util.module_from_spec(spec);sys.modules[name]=value;spec.loader.exec_module(value)
    return value
def stale(check,identity_value,changed):
    try: measure['validate_check'](check,identity_value,changed)
    except ValueError as error: return 'public_text' not in str(error)
    return False
with tempfile.TemporaryDirectory() as directory:
    synthetic=Path(directory)
    files={'CMakeLists.txt':b'project(x)\n','cmake/DreamblastConfig.cmake.in':b'config\n','.github/workflows/check.yml':b'name: check\n',
           'src/core.c':b'int core;\n','loader/dreamblast_elf.c':b'int loader;\n','tests/test_one.py':b'one\n','tools/one.py':b'tool\n',
           'tests/fixtures/sh4/vector_manifest.json':b'{"manifest":1}\n','tests/fixtures/sh4/vector_ledger.json':b'{"ledger":1}\n',
           'README.md':b'readme\n','docs/verification.md':b'verification\n'}
    for relative,data in files.items():
        target=synthetic/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
    base=measure['verification_source_hashes'](synthetic)
    assert not any(key.endswith(('README.md','docs/verification.md','.DS_Store')) for key in base), 'prose is part of the identity'
    base_check={'outcome':'passed','build_identity':identity,'artifacts':base}
    measure['validate_check'](base_check,identity,base)
    def current(relative,data,name=None):
        target=synthetic/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
        measure['validate_check'](base_check,identity,measure['verification_source_hashes'](synthetic))
        if name: print(name)
    current('README.md',b'readme\nedited wording\n','CONTROL prose-readme-edit stays current')
    current('docs/verification.md',b'verification\nedited wording\n','CONTROL prose-verification-edit stays current')
    current('src/.DS_Store',b'')
    current('src/.DS_Store',b'finder bytes')
    current('.DS_Store',b'finder bytes','CONTROL ds-store-edit stays current')
    for name,relative,edit in (('stale-source','src/core.c',lambda data:data+b' '),('stale-test','tests/test_one.py',lambda data:data+b' '),
            ('stale-tool','tools/one.py',lambda data:data+b' '),('stale-cmake-lists','CMakeLists.txt',lambda data:data+b' '),
            ('stale-cmake-module','cmake/DreamblastConfig.cmake.in',lambda data:data+b' '),
            ('stale-workflow','.github/workflows/check.yml',lambda data:data+b' '),
            ('stale-loader','loader/dreamblast_elf.c',lambda data:data+b' '),
            ('stale-vector-manifest','tests/fixtures/sh4/vector_manifest.json',lambda data:data+b' '),
            ('stale-vector-ledger','tests/fixtures/sh4/vector_ledger.json',lambda data:data+b' '),
            ('stale-line-ending','src/core.c',lambda data:data.replace(b'\n',b'\r\n'))):
        target=synthetic/relative;original=target.read_bytes();target.write_bytes(edit(original))
        refused=stale(base_check,identity,measure['verification_source_hashes'](synthetic))
        target.write_bytes(original)
        assert refused, 'an edited identity file kept the check current: '+relative
        print('CONTROL '+name+' refused')
    measure['validate_check'](base_check,identity,measure['verification_source_hashes'](synthetic))

host_check=load('measure_test_host_check','tools/check_host.py')
paced_qualify=load('measure_test_qualify_paced','tools/qualify_paced.py')
paced_driver=load('measure_test_paced_driver','tools/check_paced_host.py')
verify_text=verification['require_public_text']
FAILED_TEXT='current public text fails its checks'
def refused_as_public_text(call):
    try: call()
    except Exception as error:
        return FAILED_TEXT in str(error)
    return False
def not_public_text(call):
    try: call()
    except Exception as error: return 'public_text' not in str(error).lower()
    return True
def with_text_root(module_globals,value,call):
    saved=module_globals['TEXT_ROOT'];module_globals['TEXT_ROOT']=value
    try: return call()
    finally: module_globals['TEXT_ROOT']=saved
with tempfile.TemporaryDirectory() as directory:
    try: verify_text(Path(directory))
    except ValueError as error: assert 'public_text' in str(error) and FAILED_TEXT not in str(error), 'a missing check reads as a failed one'
    else: raise AssertionError('a root without the public text check was accepted')
    copied=Path(directory)/'public'
    copied.mkdir()
    skip=shutil.ignore_patterns('__pycache__','*.pyc','.DS_Store')
    for name in ('README.md','CMakeLists.txt'): shutil.copy2(root/name,copied/name)
    for name in ('docs','cmake','include','src','tests','tools','scripts','.github','disc'): shutil.copytree(root/name,copied/name,ignore=skip)
    verification['require_public_text'](copied)
    scratch=Path(directory)/'scratch'
    def validate_here():
        measure['validate_check'](base_check,identity,base)
    def paced_here():
        paced_qualify.qualify(scratch/'a',scratch/'b',scratch/'c',scratch/'d')
    def native_here():
        return host_check.accept_canonical_check(scratch/'a','Release','dreamblast-'+'0'*64,{},scratch/'x')
    def expectation_here():
        paced_driver.expectation(scratch/'a',scratch/'c',scratch/'d',5)
    entries=(('check-validation',measure['validate_check'].__globals__,validate_here),
             ('paced-qualification',paced_qualify.__dict__,paced_here),
             ('native-validator',host_check.__dict__,native_here),
             ('paced-expectation',paced_driver.__dict__,expectation_here))
    for name,scope,call in entries:
        assert with_text_root(scope,copied,lambda:not_public_text(call)), 'clean public text refused at '+name
    readme=copied/'README.md';clean=readme.read_bytes()
    readme.write_text(clean.decode()+'\nreview '+'WR'+'-01 is a planning identifier\n',encoding='utf-8')
    for name,scope,call in entries:
        assert with_text_root(scope,copied,lambda:refused_as_public_text(call)), 'injected identifier accepted at '+name
        print('CONTROL public-text-'+name+' refused')
    readme.write_bytes(clean)

print('PASS: measurement_contract actual fixed-work batch shapes and incorrect reports rejected')
