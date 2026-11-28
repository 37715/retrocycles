"""Encode the original native gameplay recording. Requires Pillow. GPL-2.0-or-later."""
from pathlib import Path
from PIL import Image
import bisect,io,struct,json,hashlib
import argparse
ap=argparse.ArgumentParser(description="Encode native AA_SMOKE_RECORD_MENU captures as a bounded menu clip")
ap.add_argument('frames',type=Path,help='Folder with menu-record-*.ppm and menu-record-times.txt')
args=ap.parse_args()
r=Path(__file__).resolve().parents[3]
source=args.frames
times=[float(line.split()[1]) for line in (source/'menu-record-times.txt').read_text().splitlines()]
assert len(times)==300 and all(a<b for a,b in zip(times,times[1:]))
fps=24;count=int((times[-1]-times[0])*fps);frames=[]
for i in range(count):
 t=times[0]+i/fps;idx=max(0,bisect.bisect_right(times,t)-1)
 with Image.open(source/f'menu-record-{idx:04d}.ppm') as im:
  im=im.resize((1024,576),Image.Resampling.LANCZOS)
  out=io.BytesIO();im.save(out,format='JPEG',quality=88,subsampling=0,optimize=True);frames.append(out.getvalue())
data=struct.pack('<8sIIII',b'DTCLIP1\0',len(frames),fps,1024,576)+b''.join(struct.pack('<I',len(f))+f for f in frames)
p=r/'native/light/assets/textures/menu-loop.dclip';p.write_bytes(data)
metadata={'source':'Native detached local AI practice, AA_SMOKE_RECORD_MENU; no HUD or player labels','frames':count,'fps':fps,'width':1024,'height':576,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()}
(r/'native/light/assets/menu-loop.json').write_text(json.dumps(metadata,indent=2))
print(metadata)



