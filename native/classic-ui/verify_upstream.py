"""Verify the exact upstream boundary without needing Git or network access."""
from pathlib import Path
import hashlib, json, sys

root=Path(__file__).resolve().parents[2]
manifest=json.loads((Path(__file__).parent/'upstream.json').read_text())
allowed=set(manifest['presentation_integration'])
fixes=manifest.get('compatibility_fixes',{})
changed=[]; repaired=[]; errors=[]; identical=0
extras={
    'src/render/'+name for name in ['rClassicMenuReplay.h','rLightFont.cpp','rLightFont.h','rLightSettings.cpp','rLightSettings.h','rLightTheme.h','rLightUI.cpp','rLightUI.h','rClassicImport.cpp','rClassicCamera.cpp','rClassicHUD.cpp','rClassicHelp.cpp','rClassicPresets.cpp','rClassicPresets.h','rClassicGraphics.cpp','rClassicAudio.cpp','rClassicAudio.h']
} | {'src/tron/'+name for name in ['gClassicKillPatterns.h','gLightHUD.cpp','gLightHUD.h','gLightStats.h']} | {'src/ui/uLightMath.h','src/ui/uLightSlider.h','src/ui/uLegacyImport.h','src/ui/uLegacyImport.cpp'}
for folder in ['src','config','language','models','sound','textures','resource']:
    for path in (root/folder).rglob('*'):
        name=path.relative_to(root).as_posix()
        if path.is_file() and name not in manifest['files'] and name not in extras:
            errors.append(name+' (unexpected added file)')
for name,expected in manifest['files'].items():
    path=root/name
    actual=hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None
    if actual==expected: identical+=1
    elif name in fixes and actual==fixes[name]['sha256']: repaired.append(name)
    elif name in allowed and actual: changed.append(name)
    else: errors.append(name)
for name in errors[:30]: print('FAIL: upstream mismatch '+name)
print(f'{identical} byte-identical upstream files; {len(changed)} presentation integration files; {len(repaired)} hash-pinned compatibility fixes; {len(errors)} unexpected mismatches')
if errors: sys.exit(1)
print('PASS: pinned original source/assets with documented presentation integration and exact compatibility fix hashes')
