"""Build the pinned upstream Code::Blocks translation units without an IDE."""
import argparse
import concurrent.futures
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT.parent
PROJECTS = WORK / 'build_codeblocks'
BIN = WORK / 'toolchain/w64devkit/bin'
DEPS = WORK / 'native-deps'


def run(argv, log=None, cwd=None):
    result = subprocess.run([str(x) for x in argv], cwd=cwd, capture_output=True, text=True, errors='replace')
    if log:
        log.write_text(result.stdout + result.stderr, encoding='utf-8')
    if result.returncode:
        raise RuntimeError(' '.join(str(x) for x in argv[:3]) + '\n' + (result.stdout + result.stderr)[-7000:])
    return result.stdout


def resolve(value):
    value = value.replace('\\', '/')
    if value == './libZThread.a': return DEPS / 'libZThread.a'
    if value.startswith('../armagetronad/'):
        return ROOT / value[len('../armagetronad/'):]
    if value.startswith('../dist/') or value.startswith('../debug/'):
        return DEPS / Path(value).name
    return (PROJECTS / value).resolve()


def build_project(name, variant, debug=False, smoke=False):
    game = name in ('Armagetron', 'Dedicated')
    project = ET.parse(PROJECTS / (name + '.cbp')).getroot().find('Project')
    if game:
        # Listed in the current native Makefile.am but absent in the old CBP.
        ET.SubElement(project, 'Unit', filename='../armagetronad/src/tron/gParticles.cpp')
        if name == 'Armagetron' and variant == 'Light':
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rLightFont.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rLightUI.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rLightSettings.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rClassicImport.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rClassicCamera.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rClassicHUD.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rClassicHelp.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rClassicGraphics.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rClassicAudio.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rClassicPresets.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/ui/uLegacyImport.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/tron/gLightHUD.cpp'))
            for personal in ('service.cpp', 'menu.cpp'):
                ET.SubElement(project,'Unit',filename=str(ROOT/'native/classic-ui/personal'/personal))
        if smoke and name == 'Armagetron':
            ET.SubElement(project, 'Unit', filename=str(ROOT / 'native/classic-ui/smoke.cpp'))
            ET.SubElement(project, 'Unit', filename=str(ROOT / 'native/classic-ui/preset_capture.cpp'))
    target = project.find('Build/Target')
    out_dir = WORK / 'native-build' / (variant + ('Smoke' if smoke else 'Server' if name=='Dedicated' else 'Release')) if game else DEPS
    obj_dir = out_dir / 'obj' / name
    obj_dir.mkdir(parents=True, exist_ok=True)
    output_name = next(x.get('output') for x in target.findall('Option') if x.get('output'))
    output = out_dir / Path(output_name.replace('\\', '/')).name
    if name == 'Armagetron' and variant == 'Light': output = out_dir / 'retrocycles.exe'
    options = project.findall('Compiler/Add') + target.findall('Compiler/Add')
    flags = [x.get('option') for x in options if x.get('option')]
    flags = [x for x in flags if x not in ('-std=gnu++0x', '-W', '-O2', '-O')]
    flags += ['-O0', '-g'] if debug else ['-O2']
    flags += ['-fcommon', '-Wno-deprecated-declarations']
    if game: flags += ['-ffile-prefix-map=' + str(ROOT) + '=armagetronad', '-DTRUE_ARMAGETRONAD_VERSION="0.2.9.3.1"']
    if name in ('ZThread','Dedicated'):
        # Legacy ZThread templates return a value from void; accepted by its original compiler.
        flags += ['-fpermissive']
    if name == 'mikmod':
        # MikMod's pre-SSE allocator has the same name as GCC's SIMD helper.
        # This library does not use the SIMD helper; keep its original allocator.
        flags += ['-D_MM_MALLOC_H_INCLUDED']
    if game and variant == 'Light':
        flags += ['-DAA_LIGHT_EDITION=1']
    if game and smoke:
        flags += ['-DAA_TEST_DRIVER=1']
    includes = ['-I' + str(resolve(x.get('directory'))) for x in options if x.get('directory')]
    if game:
        includes += ['-I' + str(ROOT / 'src/thirdparty/particles')]
    objects = []
    jobs = []
    newest_header = max((p.stat().st_mtime for base in (ROOT / 'src', ROOT / 'native/classic-ui/personal', PROJECTS, WORK / 'winlibs') for p in base.rglob('*.h')), default=0)
    for unit in project.findall('Unit'):
        source = resolve(unit.get('filename'))
        if source.suffix.lower() not in ('.c', '.cpp', '.cc', '.cxx'):
            continue
        if any(x.get('compile') == '0' for x in unit.findall('Option')):
            continue
        if not source.exists():
            raise FileNotFoundError(source)
        obj = obj_dir / (source.stem + '-' + hashlib.sha256(str(source).encode()).hexdigest()[:8] + '.o')
        objects.append(obj)
        cpp = source.suffix != '.c'
        cmd = [BIN / ('g++.exe' if cpp else 'gcc.exe'), *flags,
               '-std=gnu++14' if cpp else '-std=gnu89', *includes, '-c', source, '-o', obj]
        signature = hashlib.sha256((' '.join(map(str, cmd)) + hashlib.sha256(source.read_bytes()).hexdigest()).encode()).hexdigest()
        stamp = obj.with_suffix('.stamp')
        # Header mtimes participate: conservative, but never silently use stale objects.
        if obj.exists() and stamp.exists() and stamp.read_text() == signature and obj.stat().st_mtime >= newest_header:
            continue
        jobs.append((cmd, obj.with_suffix('.log'), stamp, signature))
    def compile_one(job):
        cmd, log, stamp, signature = job
        run(cmd, log)
        stamp.write_text(signature)
    print(f'{name}: compiling {len(jobs)}/{len(objects)} files', flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        list(pool.map(compile_one, jobs))
    output_type = next(x.get('type') for x in target.findall('Option') if x.get('type'))
    if output_type == '2':
        cmd = [BIN / 'ar.exe', 'rcs', output, *objects]
    else:
        libraries = []
        for x in target.findall('Linker/Add') + project.findall('Linker/Add'):
            if x.get('library'):
                lib = x.get('library')
                libraries.append(str(resolve(lib)) if ('/' in lib or '\\' in lib) else '-l' + lib.removeprefix('lib').removesuffix('.a'))
        if name == 'Armagetron' and variant == 'Light':
            branding = ROOT / 'native/classic-ui/branding'
            resource = obj_dir / 'retrocycles-icon.o'
            # windres passes input paths to a preprocessor which splits on spaces.
            run([BIN / 'windres.exe', '-i', 'retrocycles.rc', '-O', 'coff', '-o', resource],
                obj_dir / 'icon.log', cwd=branding)
            objects.append(resource)
        cmd = [BIN / 'g++.exe', *objects, '-o', output, '-static-libgcc', '-static-libstdc++']
        if output_type == '3':
            cmd += ['-shared', '-Wl,--out-implib,' + str(DEPS / ('lib' + name + '.a'))]
        elif name == 'Armagetron':
            cmd += ['-mwindows']
        cmd += libraries
        if name == 'Armagetron' and variant == 'Light': cmd += ['-ldwrite','-lole32','-luuid','-ladvapi32','-lwinhttp']
    run(cmd, obj_dir / 'link.log')
    print(f'Built {output}', flush=True)
    return output


def stage(output, variant):
    for folder in ('config', 'language', 'models', 'sound', 'textures'):
        shutil.copytree(ROOT / folder, output / folder, dirs_exist_ok=True)
    shutil.copytree(ROOT / 'resource/proto', output / 'resource/included', dirs_exist_ok=True)
    # Upstream's sortresources step names maps from XML metadata, not source filenames.
    for resource in (ROOT / 'resource/proto').rglob('*.xml'):
        meta = ET.parse(resource).getroot().attrib
        if all(key in meta for key in ('author', 'name', 'version')):
            kind = meta.get('type', 'aamap')
            if kind == 'map': kind = 'aamap'
            target = output / 'resource/included' / meta['author'] / meta.get('category','') / (meta['name']+'-'+meta['version']+'.'+kind+'.xml')
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(resource, target)
    if (ROOT / 'resource/included').exists():
        shutil.copytree(ROOT / 'resource/included', output / 'resource/included', dirs_exist_ok=True)
    # Upstream Windows staging uses these templates directly.
    for folder, filename in [('config', 'aiplayers.cfg'), ('language', 'languages.txt')]:
        shutil.copyfile(ROOT / folder / (filename + '.in'), output / folder / filename)
    for p in DEPS.glob('*.dll'):
        shutil.copy2(p, output / p.name)
    for p in (WORK / 'winlibs').rglob('*.dll'):
        shutil.copy2(p, output / p.name)
    shutil.copy2(ROOT / 'COPYING.txt', output / 'COPYING.txt')
    for p in (output / 'language').glob('*.txt*'):
        text = p.read_text(encoding='latin1')
        text=text.replace('@progtitle@', 'retrocycles' if variant == 'Light' else 'Armagetron Advanced').replace('@progname@','armagetronad')
        p.write_text(text, encoding='latin1')
    if variant == 'Light':
        # Only the new font is overlaid. World assets and defaults are stock.
        shutil.copytree(ROOT / 'native/light/assets/fonts', output / 'fonts', dirs_exist_ok=True)
        # Replace only our generated preset asset folder; do not retain obsolete previews.
        presets = (output / 'presets').resolve()
        assert presets.parent == output.resolve()
        if presets.exists(): shutil.rmtree(presets)
        shutil.copytree(ROOT / 'native/classic-ui/presets', presets)
        shutil.copytree(ROOT / 'native/classic-ui/audio', output / 'classic-audio', dirs_exist_ok=True)
        shutil.copytree(ROOT / 'native/classic-ui/personal/ranks', output / 'personal-ranks', dirs_exist_ok=True)
    (output / 'profile').mkdir(exist_ok=True)
    program='retrocycles.exe' if variant=='Light' else 'armagetronad.exe'
    (output / 'Launch.cmd').write_text('@echo off\ncd /d "%~dp0"\nstart "" '+program+' --datadir . --userdatadir profile --userconfigdir profile\n')
    if variant=='Light':
        (output / 'Diagnose-kills.cmd').write_text('@echo off\ncd /d "%~dp0"\nset RETROCYCLES_KILL_DIAGNOSTICS=1\nstart "" retrocycles.exe --datadir . --userdatadir profile --userconfigdir profile\n')
        shutil.copy2(ROOT / 'native/classic-ui/Diagnose-turns.cmd', output / 'Diagnose-turns.cmd')



def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--variant', choices=['Classic', 'Light'], default='Classic')
    parser.add_argument('--debug', action='store_true')
    parser.add_argument('--dedicated', action='store_true')
    parser.add_argument('--smoke', action='store_true')
    args = parser.parse_args()
    os.environ['PATH'] = str(BIN) + os.pathsep + os.environ['PATH']
    for name in ['SDL', 'SDL_image', 'mikmod', 'SDL_mixer']:
        build_project(name, args.variant, args.debug)
    if args.dedicated: build_project('ZThread',args.variant,args.debug)
    exe = build_project('Dedicated' if args.dedicated else 'Armagetron', args.variant, args.debug, args.smoke)
    stage(exe.parent, args.variant)
    lock=json.loads((ROOT / 'native/light/toolchain-lock.json').read_text())
    try:
        if not (ROOT/'.git').exists(): raise RuntimeError('Source archive')
        revision=run(['git', '-C', ROOT, 'rev-parse', 'HEAD']).strip()
        dirty=bool(run(['git','-C',ROOT,'status','--porcelain']).strip())
    except RuntimeError:
        revision=lock['source_base']; dirty=True
    (exe.parent / ('dedicated-manifest.json' if args.dedicated else 'build-manifest.json')).write_text(json.dumps({
        'variant': args.variant, 'compiler': run([BIN / 'g++.exe', '--version']).splitlines()[0],
        'source_revision': revision, 'modified_source': dirty, 'architecture':'x86',
        'upstream_release':'0.2.9.3.1', 'upstream_commit':lock['source_base'],
        'build_codeblocks':lock['build_codeblocks'], 'winlibs':lock['winlibs'],
        'smoke_driver':args.smoke, 'configuration':'Debug' if args.debug else 'Release',
        'executable': exe.name, 'sha256': hashlib.sha256(exe.read_bytes()).hexdigest(),
    }, indent=2))


if __name__ == '__main__':
    main()
