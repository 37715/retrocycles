"""Release gate for data staging, original mechanics, and generated PCM assets."""
import hashlib, json, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
WORK=ROOT.parent
CORE=['gCycleMovement','eGrid','eGameObject','gAIBase','gAICharacter','nNetwork','nNetObject']

def check_runtime(path):
    assert (path/'resource/included/Anonymous/polygon/regular/square-1.0.1.aamap.xml').is_file(), 'Offline default map missing'
    default=(path/'config/default.cfg').read_text()
    assert 'INCLUDE keys_cursor.cfg' in default, 'First-run steering bindings missing'
    assert '--userconfigdir profile' in (path/'Launch.cmd').read_text(), 'Profile isolation missing'
    for name in ['cycle_body.mod','cycle_front.mod','cycle_rear.mod']:
        assert (path/'models'/name).read_bytes()==(ROOT/'native/light/assets/models'/name).read_bytes(), 'Current dart mesh missing: '+name
    # The stereo noise loop has legitimate adjacent sample steps. Use the
    # channel-aware seam/slope checks, rather than the old mono sine threshold.
    from verify_audio import verify as verify_sound
    for name in ['cyclrun','turn','scrape','crash','focus','activate']:
        verify_sound(name,path/'sound'/f'{name}.wav')
    from verify_vehicle import verify
    verify()

def compare_objects():
    records={}
    for stem in CORE:
        paths=[next((WORK/'native-build'/(v+'Release')/'obj/Armagetron').glob(stem+'-*.o')) for v in ('Classic','Light')]
        hashes=[hashlib.sha256(p.read_bytes()).hexdigest() for p in paths]
        assert hashes[0]==hashes[1], f'Core object differs: {stem}'
        records[stem]=hashes[0]
    return records

if __name__=='__main__':
    check_runtime(Path(sys.argv[1]) if len(sys.argv)>1 else WORK/'native-build/LightRelease')
    print('Runtime assets: PASS')
    if '--core' in sys.argv:
        print(json.dumps(compare_objects(),indent=2))
        print('Seven core simulation/network objects are byte-identical: PASS')
