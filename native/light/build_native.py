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


def run(argv, log=None):
    result = subprocess.run([str(x) for x in argv], capture_output=True, text=True, errors='replace')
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
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rLightRenderer.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rLightUI.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/render/rLightSettings.cpp'))
            ET.SubElement(project,'Unit',filename=str(ROOT/'src/tron/gLightHUD.cpp'))
        if smoke and name == 'Armagetron':
            ET.SubElement(project, 'Unit', filename=str(ROOT / 'native/light/tests/smoke.cpp'))
    target = project.find('Build/Target')
    out_dir = WORK / 'native-build' / (variant + ('Smoke' if smoke else 'Server' if name=='Dedicated' else 'Release')) if game else DEPS
    obj_dir = out_dir / 'obj' / name
    obj_dir.mkdir(parents=True, exist_ok=True)
    output_name = next(x.get('output') for x in target.findall('Option') if x.get('output'))
    output = out_dir / Path(output_name.replace('\\', '/')).name
    if name == 'Armagetron' and variant == 'Light': output = out_dir / 'detached.exe'
    options = project.findall('Compiler/Add') + target.findall('Compiler/Add')
    flags = [x.get('option') for x in options if x.get('option')]
    flags = [x for x in flags if x not in ('-std=gnu++0x', '-W', '-O2', '-O')]
    flags += ['-O0', '-g'] if debug else ['-O2']
    flags += ['-fcommon', '-Wno-deprecated-declarations']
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
    newest_header = max((p.stat().st_mtime for base in (ROOT / 'src', PROJECTS, WORK / 'winlibs') for p in base.rglob('*.h')), default=0)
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
        cmd = [BIN / 'g++.exe', *objects, '-o', output, '-static-libgcc', '-static-libstdc++']
        if output_type == '3':
            cmd += ['-shared', '-Wl,--out-implib,' + str(DEPS / ('lib' + name + '.a'))]
        elif name == 'Armagetron':
            cmd += ['-mwindows']
        cmd += libraries
        if name == 'Armagetron' and variant == 'Light': cmd += ['-ldwrite']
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
        if not (output / folder / filename).exists():
            shutil.copyfile(ROOT / folder / (filename + '.in'), output / folder / filename)
    for p in DEPS.glob('*.dll'):
        shutil.copy2(p, output / p.name)
    for p in (WORK / 'winlibs').rglob('*.dll'):
        shutil.copy2(p, output / p.name)
    shutil.copy2(ROOT / 'COPYING.txt', output / 'COPYING.txt')
    for p in (output / 'language').glob('*.txt*'):
        text = p.read_text(encoding='latin1')
        text=text.replace('@progtitle@', 'detached' if variant == 'Light' else 'Armagetron Advanced').replace('@progname@','armagetronad')
        if variant=='Light':
            # Lowercase translation templates before user names/chat are substituted.
            # Keep locale identifiers, include paths, colour codes and escapes intact.
            result=[]
            for line in text.splitlines(keepends=True):
                match=re.match(r'(\s*[^\s#]+\s+)(.*?)(\r?\n)?$',line)
                if match and match[1].strip().lower() not in ('language','include','encoding'):
                    parts=re.split(r'(0x(?:[0-9a-fA-F]{6}|RESETT)|\\.)',match[2])
                    value=''.join(part if i%2 else part.lower() for i,part in enumerate(parts))
                    line=match[1]+value+(match[3] or '')
                result.append(line)
            text=''.join(result)
            text=re.sub(r'(?m)^game_name\s+.*$', 'game_name detached', text)
        p.write_text(text, encoding='latin1')
    if variant == 'Light':
        # Remove only Look controls; Glance controls remain bindable.
        for cfg in (output / 'config').rglob('*.cfg'):
            lines=cfg.read_text(encoding='latin1').splitlines(keepends=True)
            cfg.write_text(''.join(line for line in lines if not re.search(r'\bPLAYER_BIND\s+(LOOK_LEFT|LOOK_RIGHT|BANK_UP|BANK_DOWN)\b',line)),encoding='latin1')
        # settings.cfg loads after user.cfg. Its legacy camera defaults would
        # otherwise overwrite the saved sliders on every launch.
        visual=output / 'config/settings_visual.cfg'
        owned={'CAMERA_CUSTOM_BACK','CAMERA_CUSTOM_RISE','CAMERA_CUSTOM_PITCH',
               'CAMERA_CUSTOM_BACK_FROMSPEED','CAMERA_CUSTOM_RISE_FROMSPEED','CAMERA_CUSTOM_TURN_SPEED',
               'CAMERA_GLANCE_BACK','CAMERA_GLANCE_RISE','CAMERA_GLANCE_PITCH',
               'CAMERA_GLANCE_BACK_FROMSPEED','CAMERA_GLANCE_RISE_FROMSPEED'}
        visual.write_text(''.join(line for line in visual.read_text().splitlines(keepends=True)
                                  if not line.split() or line.split()[0].upper() not in owned))
        for folder in ('textures','models','sound','fonts'):
            shutil.copytree(ROOT / 'native/light/assets' / folder, output / folder, dirs_exist_ok=True)
        (output / 'config/autoexec.cfg').write_text('''# Presentation only; original match/physics settings are retained.
FLOOR_RED .938
FLOOR_GREEN .961
FLOOR_BLUE .982
GRID_SIZE 8
FLOOR_DETAIL 2
FLOOR_MIRROR 0
UPPER_SKY 0
LOWER_SKY 0
SKY_WOBBLE 0
MOVIEPACK 0
USE_DISPLAYLISTS 0
FILTER_COLOR_SERVER_NAMES 0
FILTER_DARK_COLOR_SERVER_NAMES 0
FONT_BIG_THRESHOLD_WIDTH 0
FONT_BIG_THRESHOLD_HEIGHT 0
CUSTOM_SCREEN_WIDTH 1280
CUSTOM_SCREEN_HEIGHT 720
SHOW_FPS 0
HIGH_RIM 0
SPARKS 0
EXPLOSION 0
ZONE_ALPHA .3
ZONE_HEIGHT .3
''')
        with (output / 'config/default.cfg').open('a') as f:
            f.write('''\n# Initial edition preferences. Saved user choices take precedence on later launches.
FULLSCREEN 0
ARMAGETRON_WINDOWSIZE 14
ARMAGETRON_WINDOWSIZE_W 1280
ARMAGETRON_WINDOWSIZE_H 720
COLOR_R_1 3
COLOR_G_1 5
COLOR_B_1 13
SOUND_QUALITY 3
SOUND_CHANNELS 2
START_CAM_1 1
START_FOV_1 85
CAMERA_CUSTOM_RISE 19.5
CAMERA_CUSTOM_BACK 20
CAMERA_CUSTOM_PITCH -0.75
CAMERA_GLANCE_BACK 20
CAMERA_GLANCE_RISE 19.5
CAMERA_GLANCE_PITCH -0.75
CAMERA_CUSTOM_TURN_SPEED 4
CAMERA_CUSTOM_BACK_FROMSPEED .5
CAMERA_CUSTOM_RISE_FROMSPEED .4
CAMERA_GLANCE_BACK_FROMSPEED .5
CAMERA_GLANCE_RISE_FROMSPEED .4
INCLUDE keys_cursor.cfg
CYCLE_TURN_LEFT_TOOLTIP 0 0 0 0 0
CYCLE_TURN_RIGHT_TOOLTIP 0 0 0 0 0
CYCLE_BRAKE_TOOLTIP 0 0 0 0 0
GLANCE_BACK_TOOLTIP 0 0 0 0 0
GLANCE_LEFT_TOOLTIP 0 0 0 0 0
GLANCE_RIGHT_TOOLTIP 0 0 0 0 0
SWITCH_VIEW_TOOLTIP 0 0 0 0 0
CHAT_TOOLTIP 0 0 0 0 0
INGAME_MENU_TOOLTIP 0 0 0 0 0
''')
    (output / 'profile').mkdir(exist_ok=True)
    program='detached.exe' if variant=='Light' else 'armagetronad.exe'
    (output / 'Launch.cmd').write_text('@echo off\ncd /d "%~dp0"\nstart "" '+program+' --datadir . --userdatadir profile --userconfigdir profile\n')
    if variant=='Light':
        (output / 'Diagnose-kills.cmd').write_text('@echo off\ncd /d "%~dp0"\nset DETACHED_KILL_DIAGNOSTICS=1\nstart "" detached.exe --datadir . --userdatadir profile --userconfigdir profile\n')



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
        'build_codeblocks':lock['build_codeblocks'], 'winlibs':lock['winlibs'],
        'smoke_driver':args.smoke, 'configuration':'Debug' if args.debug else 'Release',
        'executable': exe.name, 'sha256': hashlib.sha256(exe.read_bytes()).hexdigest(),
    }, indent=2))


if __name__ == '__main__':
    main()
