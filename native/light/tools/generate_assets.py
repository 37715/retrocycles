"""Original procedural art and PCM audio for detached. Requires Pillow and NumPy."""
from pathlib import Path
import math
import shutil
import wave
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ASSETS = Path(__file__).resolve().parents[1] / 'assets'


def model(path, rings, extra=(), faceted=False):
    vertices, faces = [], []
    for group in [rings, *extra]:
        offset=len(vertices); n=len(group[0]); last=(len(group)-1)*n+offset+1
        vertices.extend(v for ring in group for v in ring)
        for j in range(len(group)-1):
            for i in range(n):
                a, b = offset+j*n+i+1, offset+j*n+(i+1)%n+1
                faces.extend([(a,b,b+n),(a,b+n,a+n)])
        for i in range(1,n-1):
            faces.extend([(offset+1,offset+i+2,offset+i+1),(last,last+i,last+i+1)])
    if faceted:
        # The native loader averages normals across shared indices. Split the
        # corners so each deliberately broad triangle keeps its true face normal.
        vertices=[vertices[index-1] for face in faces for index in face]
        faces=[(i+1,i+2,i+3) for i in range(0,len(vertices),3)]
    path.write_text(''.join(f'v {i+1} {x:.5f} {y:.5f} {z:.5f}\n' for i,(x,y,z) in enumerate(vertices))+
                    ''.join(f'f {a} {b} {c}\n' for a,b,c in faces))


def generate_models():
    models=ASSETS/'models';models.mkdir(parents=True,exist_ok=True)
    # The Light loader retains the original three filenames, now interpreted
    # as shell / coloured inset / keel. All use static body coordinates: wheel
    # offsets and rotations are deliberately absent in the Light render branch.
    # Measured original body + positioned wheel bounds before the engine's
    # common -1.5 x translation and .5 scale:
    # x [-.743500, 2.279770], y [-.393152, .394117], z [.011752, 1.546880].
    centre=.0004825
    # x, half-width, belly, shoulder, crown. The blunt high stern and long low
    # pointed bow give an unmistakable forward direction without exposed wheels.
    sections=[
        (-.743500,.220,.220,.700,1.050),
        (-.420000,.360,.180,.860,1.450),
        (.200000,.3936345,.180,.920,1.546880),
        (1.100000,.320,.140,.660,1.150),
        (2.080000,.070,.180,.300,.560),
        (2.279770,.016,.260,.290,.350),
    ]

    def shell_ring(section):
        x,w,bottom,shoulder,top=section
        bevel=min(.12,(top-bottom)*.18)
        lower_bevel=min(.04,(top-bottom)*.12)
        recess=min(.10,(top-bottom)*.18)
        # A recessed central bed carries the inset. Two broad ceramic shoulders
        # meet the bed through real bevels, so no coplanar paint/decal is needed.
        profile=[(0,bottom),(.72*w,bottom+lower_bevel),(w,shoulder),
                 (.88*w,top-bevel),(.67*w,top),(.54*w,top-recess),
                 (-.54*w,top-recess),(-.67*w,top),(-.88*w,top-bevel),
                 (-w,shoulder),(-.72*w,bottom+lower_bevel)]
        return [(x,centre+y,z) for y,z in profile]

    model(models/'cycle_body.mod',[shell_ring(s) for s in sections],faceted=True)

    def section_at(x):
        for a,b in zip(sections,sections[1:]):
            if a[0]<=x<=b[0]:
                t=(x-a[0])/(b[0]-a[0])
                return (x,*(a[i]+(b[i]-a[i])*t for i in range(1,5)))
        raise ValueError(x)

    inset=[]
    for x in [-.63,-.42,.20,1.10,1.98]:
        _,width,_,_,crown=section_at(x)
        w=width*.49;top=crown-.035;bottom=crown-.108
        # A broad, softly bevelled panel sits below the crown, with an exposed
        # gap to its ceramic surround. Its lower face is buried in the shell.
        profile=[(-.86*w,bottom),(.86*w,bottom),(w,bottom+.014),
                 (w,top-.015),(.86*w,top),(-.86*w,top),
                 (-w,top-.015),(-w,bottom+.014)]
        inset.append([(x,centre+y,z) for y,z in profile])
    # Slim colour inlays on the sloping shoulders remain visible from low
    # cameras, where the ceramic crown naturally occludes the recessed top.
    # Their inside faces are buried and their outer faces clear the shell by
    # .009 model units, avoiding coplanar flicker without changing the bounds.
    shoulders=[]
    for side in (-1,1):
        rings=[]
        for x,lo,hi in [(-.42,.44,.61),(.20,.30,.92),(1.10,.30,.92),(1.85,.45,.59)]:
            _,w,belly,shoulder,crown=section_at(x)
            bevel=min(.12,(crown-belly)*.18)
            lower=shoulder+(crown-bevel-shoulder)*lo
            upper=shoulder+(crown-bevel-shoulder)*hi
            lower_y=w*(1-.12*lo);upper_y=w*(1-.12*hi)
            profile=[(lower_y-.005,lower),(lower_y+.009,lower),
                     (upper_y+.009,upper),(upper_y-.005,upper)]
            if side<0:
                profile=[(-y,z) for y,z in reversed(profile)]
            rings.append([(x,centre+y,z) for y,z in profile])
        shoulders.append(rings)
    model(models/'cycle_front.mod',inset,extra=shoulders,faceted=True)

    keel=[]
    for x,w,bottom,top in [(-.56,.08,.13,.34),(-.10,.14,.025,.32),
                          (.75,.14,.011752,.28),(1.65,.07,.035,.25),
                          (2.14,.012,.20,.30)]:
        profile=[(-.48*w,bottom),(.48*w,bottom),(w,bottom+.055),
                 (.78*w,top),(-.78*w,top),(-w,bottom+.055)]
        keel.append([(x,centre+y,z) for y,z in profile])
    model(models/'cycle_rear.mod',keel,faceted=True)


def generate_graphics():
    textures, models = ASSETS/'textures', ASSETS/'models'
    textures.mkdir(parents=True, exist_ok=True)
    models.mkdir(exist_ok=True)
    # Seamless neutral surface: no grid or texture noise.
    for name in ['floor.png','floor_a.png','floor_b.png']:
        Image.new('RGB',(64,64),'white').save(textures/name)
    Image.new('RGBA',(64,64),(255,255,255,255)).save(textures/'dir_wall.png')
    rim = Image.new('RGBA',(64,128),(223,232,239,255))
    rd = ImageDraw.Draw(rim); rd.rectangle((0,0,63,3),fill=(115,141,161,255))
    rim.save(textures/'rim_wall.png')
    Image.new('RGB',(64,64),(243,248,252)).save(textures/'sky.png')
    # Transparent body surface picks up the player's actual cycle colour.
    body = Image.new('RGBA',(128,128),(255,255,255,0))
    bd = ImageDraw.Draw(body)
    bd.rectangle((10,20,117,29),fill=(240,247,251,240))
    bd.rectangle((115,0,127,127),fill=(190,211,224,255))
    body.save(textures/'cycle_body.png')
    Image.new('RGBA',(128,128),(189,209,222,255)).save(textures/'cycle_wheel.png')
    generate_models()
    # Font atlas retains all 256 legacy byte slots and therefore player-name support.
    font = ImageFont.truetype(str(ASSETS/'fonts/Manrope.ttf'),58)
    font.set_variation_by_name('Medium')
    for name,offset in [('font.png',0),('font_extra.png',128)]:
        atlas=Image.new('RGBA',(1024,512),(255,255,255,0)); draw=ImageDraw.Draw(atlas)
        for i in range(128):
            code=i+offset
            if code<32 or 127<=code<160: continue
            glyph=bytes([code]).decode('latin1')
            width=font.getlength(glyph)
            tile=Image.new('RGBA',(80,64),(255,255,255,0))
            ImageDraw.Draw(tile).text((0,-3),glyph,font=font,fill=(255,255,255,255))
            glyph_width=max(1,int(width+.5))
            tile=tile.crop((0,0,glyph_width,64))
            # Native 4:3 font cells render at 2/3 horizontal scale; compensate here.
            tile=tile.resize((min(60,max(1,round(glyph_width*1.5))),64),Image.Resampling.LANCZOS)
            atlas.alpha_composite(tile,((i%16)*64+(64-tile.width)//2,(i//16)*64))
        atlas.save(textures/name)
    # Small atlas uses the native 5x9 cell geometry; high-resolution font is preferred.
    small=Image.new('RGBA',(1024,1024),(255,255,255,0)); draw=ImageDraw.Draw(small)
    smallfont=ImageFont.truetype(str(ASSETS/'fonts/Manrope.ttf'),45)
    for i in range(224):
        glyph=bytes([i+32]).decode('latin1'); width=smallfont.getlength(glyph)
        draw.text(((i%16)*40+(40-width)/2,(i//16)*72+5),glyph,font=smallfont,fill='white')
    small.save(textures/'font_s.png')


def generate_audio():
    from generate_audio15 import generate_audio as stereo_audio
    return stereo_audio()


if __name__=='__main__':
    import sys
    if '--models' in sys.argv:
        generate_models();print('Generated faceted ceramic dart: shell, inset and keel.')
    elif '--audio' in sys.argv:
        generate_audio();print('Generated tactile detached audio.')
    else:
        generate_graphics(); generate_audio(); print('Generated detached graphics and audio.')
