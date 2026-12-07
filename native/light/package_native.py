"""Assemble a portable runtime and its complete modified native build sources."""
import argparse, hashlib, json, os, re, shutil, subprocess, zipfile
from pathlib import Path
from build_native import ROOT, WORK, BIN, stage

SYSTEM={'kernel32.dll','user32.dll','gdi32.dll','shell32.dll','winmm.dll','advapi32.dll',
        'msvcrt.dll','ole32.dll','oleaut32.dll','imm32.dll','version.dll','wsock32.dll',
        'ws2_32.dll','opengl32.dll','glu32.dll','comdlg32.dll','comctl32.dll','setupapi.dll','dwrite.dll'}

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
    manifest=json.loads((build/'build-manifest.json').read_text())
    assert not manifest['smoke_driver'], 'Never distribute the test driver'
    if args.variant=='Light':
        subprocess.run([os.sys.executable,str(ROOT/'native/classic-ui/verify_windows_icon.py'),
                        str(build/manifest['executable'])],check=True)
    program=manifest['executable'];assert hashlib.sha256((build/program).read_bytes()).hexdigest()==manifest['sha256']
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
