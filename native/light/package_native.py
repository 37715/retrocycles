"""Assemble a portable runtime and its complete modified native build sources."""
import argparse, hashlib, json, os, re, shutil, subprocess, zipfile
from pathlib import Path
from build_native import ROOT, WORK, BIN, stage

SYSTEM={'kernel32.dll','user32.dll','gdi32.dll','shell32.dll','winmm.dll','advapi32.dll',
        'msvcrt.dll','ole32.dll','oleaut32.dll','imm32.dll','version.dll','wsock32.dll',
        'ws2_32.dll','opengl32.dll','glu32.dll','comdlg32.dll','comctl32.dll','setupapi.dll','dwrite.dll','winhttp.dll'}

def validate_release(build, variant, source_root=ROOT):
    """Bind the packaged executable and assets to one clean source revision."""
    manifest=json.loads((build/'build-manifest.json').read_text())
    expected={'variant':variant, 'configuration':'Release', 'architecture':'x86',
              'smoke_driver':False, 'modified_source':False,
              'executable':'retrocycles.exe' if variant=='Light' else 'armagetronad.exe'}
    for key,value in expected.items():
        if type(manifest.get(key)) is not type(value) or manifest[key]!=value:
            raise RuntimeError('Not a clean release build: '+key)
    revision=subprocess.check_output(['git','-C',str(source_root),'rev-parse','HEAD'],text=True).strip()
    if manifest.get('source_revision')!=revision:
        raise RuntimeError('Build is stale: rebuild the current source revision before packaging')
    if subprocess.check_output(['git','-C',str(source_root),'status','--porcelain','--untracked-files=all'],text=True).strip():
        raise RuntimeError('Source has uncommitted changes: commit and rebuild before packaging')
    lock=json.loads((source_root/'native/light/toolchain-lock.json').read_text())
    for key,locked in [('upstream_commit','source_base'),('build_codeblocks','build_codeblocks'),('winlibs','winlibs')]:
        if manifest.get(key)!=lock[locked]:
            raise RuntimeError('Build dependency differs from current lock: '+key)
    if hashlib.sha256((build/manifest['executable']).read_bytes()).hexdigest()!=manifest.get('sha256'):
        raise RuntimeError('Executable SHA256 differs from build manifest')
    return manifest

def validate_dlls(folder, executable):
    files={p.name.lower():p for p in folder.iterdir() if p.is_file()}
    pending=[executable]; seen=set(); result={}
    while pending:
        name=pending.pop()
        if name.lower() in seen: continue
        seen.add(name.lower())
        dump=subprocess.check_output([str(BIN/'objdump.exe'),'-p',str(files[name.lower()])],text=True)
        imports=re.findall(r'DLL Name:\s+(\S+)',dump)
        result[name]=imports
        for dep in imports:
            if dep.lower() in SYSTEM: continue
            if dep.lower() not in files: raise RuntimeError('Missing DLL: '+dep)
            pending.append(dep)
    return result

def archive_tree(z, root, prefix, omit=()):
    for p in root.rglob('*'):
        rel=p.relative_to(root)
        if p.is_file() and not any(x in rel.parts for x in ('.git','__pycache__','node_modules',*omit)):
            z.write(p,str(Path(prefix)/rel))

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--variant',default='Light',choices=['Light','Classic'])
    ap.add_argument('--destination',required=True);args=ap.parse_args()
    destination=Path(args.destination).resolve();destination.mkdir(parents=True,exist_ok=True)
    build=WORK/'native-build'/(args.variant+'Release')
    manifest=validate_release(build,args.variant)
    if args.variant=='Light':
        subprocess.run([os.sys.executable,str(ROOT/'native/classic-ui/verify_windows_icon.py'),
                        str(build/manifest['executable'])],check=True)
    program=manifest['executable']
    subprocess.run([os.sys.executable,str(ROOT/'native/classic-ui/verify_upstream.py')],check=True)
    name='retrocycles-classic-ui-preview-18' if args.variant=='Light' else 'Armagetron-Classic'
    # Fresh generation, never copy a developer/user profile into the deliverable.
    staging=WORK/'packages'/name
    if staging.exists():
        assert staging.resolve().parent==(WORK/'packages').resolve()
        shutil.rmtree(staging)
    staging.mkdir(parents=True)
    stage(staging,args.variant)
    for folder in ['config','models','sound','textures']:
        for source in (ROOT/folder).rglob('*'):
            if source.is_file():
                target=staging/source.relative_to(ROOT)
                assert source.read_bytes()==target.read_bytes(), 'Runtime asset changed: '+str(source)
    if args.variant=='Light':
        assert not (staging/'rcl-menu.png').exists(), 'Obsolete menu logo atlas must not ship'
    assert not any((staging/'profile').rglob('*')), 'Runtime must start with an empty profile'
    shutil.copytree(ROOT/'native/light/licenses',staging/'licenses',dirs_exist_ok=True)
    shutil.copy2(build/program,staging/program)
    shutil.copy2(build/'build-manifest.json',staging/'build-manifest.json')
    for source,target in [('README.md','READ-ME.txt'),('ASSETS.md','ASSETS.txt')]:
        shutil.copy2(ROOT/'native/light'/source,staging/target)
    shutil.copy2(ROOT/'docs/evidence/classic-ui/acceptance.txt',staging/'VERIFICATION.txt')
    imports=validate_dlls(staging,program)
    (staging/'runtime-dependencies.json').write_text(json.dumps(imports,indent=2))
    with zipfile.ZipFile(destination/(name+'.zip'),'w',zipfile.ZIP_DEFLATED) as z:
        archive_tree(z,staging,name)
    with zipfile.ZipFile(destination/'retrocycles-classic-ui-source-18.zip','w',zipfile.ZIP_DEFLATED) as z:
        # Complete native build inputs and pinned dependency sources.
        for folder in ['src','config','language','resource','models','sound','textures','native','batch']:
            archive_tree(z,ROOT/folder,'retrocycles-source/armagetronad/'+folder)
        for filename in ['COPYING.txt','README','README.md','AGENTS.md','BUILD.md','HANDOFF.md','AUTHORS','configure.ac','Makefile.am','.gitattributes']:
            if (ROOT/filename).exists(): z.write(ROOT/filename,'retrocycles-source/armagetronad/'+filename)
        for dep in ['build_codeblocks','winlibs']:
            archive_tree(z,WORK/dep,'retrocycles-source/'+dep,omit=('.source-revision',))
            revision=(WORK/dep/'.source-revision').read_text().strip() if (WORK/dep/'.source-revision').exists() else subprocess.check_output(['git','-C',str(WORK/dep),'rev-parse','HEAD'],text=True).strip()
            z.writestr('retrocycles-source/'+dep+'/.source-revision',revision)
        archive_tree(z,ROOT/'docs/evidence/classic-ui','retrocycles-source/armagetronad/docs/evidence/classic-ui')
        z.writestr('retrocycles-source/BUILD.txt','Read armagetronad/native/light/README.md. Dependencies are included; bootstrap.ps1 downloads the SHA256-pinned compiler.\n')
    print('Runtime closure validated. Packaged '+str(destination/(name+'.zip')))

if __name__=='__main__': main()
