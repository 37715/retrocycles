"""Compare Windows' executable and live window icons to the packaged artwork."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import sys, struct, time

user = c.WinDLL("user32", use_last_error=True)
gdi = c.WinDLL("gdi32", use_last_error=True)
user.PrivateExtractIconsW.argtypes = [w.LPCWSTR, c.c_int, c.c_int, c.c_int, c.POINTER(w.HICON), c.c_void_p, w.UINT, w.UINT]
user.PrivateExtractIconsW.restype = w.UINT
user.SendMessageTimeoutW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM, w.UINT, w.UINT, c.POINTER(c.c_size_t)]
user.DestroyIcon.argtypes = [w.HICON]
class IconInfo(c.Structure):
    _fields_=[('icon',w.BOOL),('x',w.DWORD),('y',w.DWORD),('mask',w.HBITMAP),('color',w.HBITMAP)]
class Bitmap(c.Structure):
    _fields_=[('type',w.LONG),('width',w.LONG),('height',w.LONG),('stride',w.LONG),('planes',w.WORD),('depth',w.WORD),('bits',c.c_void_p)]
user.GetIconInfo.argtypes=[w.HICON,c.POINTER(IconInfo)]
gdi.GetObjectW.argtypes=[w.HANDLE,c.c_int,c.c_void_p]
gdi.GetBitmapBits.argtypes=[w.HBITMAP,w.LONG,c.c_void_p]
gdi.DeleteObject.argtypes=[w.HANDLE]

def read_icon(handle):
    icon=IconInfo()
    assert user.GetIconInfo(handle,c.byref(icon)), 'Windows did not return a readable icon'
    try:
        bitmap=Bitmap()
        assert gdi.GetObjectW(icon.color,c.sizeof(bitmap),c.byref(bitmap))
        data=c.create_string_buffer(bitmap.stride*bitmap.height)
        assert gdi.GetBitmapBits(icon.color,len(data),data)==len(data)
        return bitmap.width,bitmap.height,data.raw
    finally:
        gdi.DeleteObject(icon.mask)
        gdi.DeleteObject(icon.color)

def extract(path,size):
    handle=w.HICON()
    assert user.PrivateExtractIconsW(str(path),0,size,size,c.byref(handle),None,1,0)==1 and handle.value, f'No {size}px icon in {path.name}'
    try:
        return read_icon(handle)
    finally:
        user.DestroyIcon(handle)

def check_animation(label, opening, samples):
    width, height, _ = opening
    for index, (w, h, pixels) in enumerate(samples):
        where = f'{label} window icon at sample {index}'
        assert (w, h) == (width, height), f'Wrong size for {where}: {w}x{h}'
        alpha = pixels[3::4]
        assert len(alpha) == w*h and max(alpha) == 255, f'No opaque pixels in {where}'
        assert all(alpha[i] == 0 for i in (0, w-1, -w, -1)), f'Opaque corner in {where}'

    assert opening in samples, f'{label} window icon never matched the opening artwork'
    first = samples.index(opening)
    last = len(samples) - 1 - samples[::-1].index(opening)
    animated = set(samples[first+1:last]) - {opening}
    assert len(animated) >= 8, (
        f'{label} window icon must show 8 distinct animated frames between appearances '
        f'of the opening artwork, saw {len(animated)}')
    print(f'PASS: {label} window icon at {width}px showed {len(animated)} distinct '
          'animated frames and returned to the opening artwork')

def check_window(hwnd, art):
    # Match the SM_CXSMICON and SM_CXICON system metrics used by the client.
    sizes = [user.GetSystemMetrics(49), user.GetSystemMetrics(11)]
    openings = [extract(art, size) for size in sizes]
    samples = [[], []]
    # Cover the full 12.8-second loop, allowing for launch and scheduling jitter.
    start = time.monotonic()
    while time.monotonic() - start < 15:
        for kind in (0, 1):
            handle = c.c_size_t()
            assert user.SendMessageTimeoutW(hwnd, 0x7f, kind, 0, 2, 3000, c.byref(handle)) and handle.value, 'Window icon missing'
            # WM_GETICON returns a borrowed handle. Only read_icon's bitmap copies are ours.
            samples[kind].append(read_icon(handle.value))
        time.sleep(0.125)
    for kind, label in enumerate(('small', 'large')):
        check_animation(label, openings[kind], samples[kind])

exe=Path(sys.argv[1]).resolve()
art=Path(__file__).resolve().parent/'branding/retrocycles.ico'
blob=art.read_bytes()
count=struct.unpack_from('<H',blob,4)[0]
sizes=[blob[6+16*i] or 256 for i in range(count)]
assert {16,20,24,32,40,48,64,128,256}.issubset(sizes)
for size in sizes:
    expected=extract(art,size)
    alpha=expected[2][3::4]
    assert len(alpha)==size*size and max(alpha)==255, f'No opaque icon pixels at {size}px'
    assert all(alpha[i]==0 for i in (0,size-1,-size,-1)), f'Background tile detected at {size}px'
    if size <= 64:
        # The taskbar lettering should fill the middle 44% of the icon.
        # A straight reduction of the large crest leaves dark gaps here.
        red = expected[2][2::4]
        for y in range(round(.28*size), round(.72*size)):
            ink = sum(v > 128 for v in red[y*size:(y+1)*size])
            assert ink >= size*.22, f'Undersized RCL lettering at {size}px on row {y}'
    assert expected[:2]==(size,size) and any(expected[2]) and extract(exe,size)==expected, f'Icon mismatch at {size}px'
print('PASS: executable matches the ICO at all sizes:',sizes)
if len(sys.argv)>2:
    check_window(int(sys.argv[2]), art)
