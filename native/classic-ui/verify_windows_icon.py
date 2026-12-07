"""Compare Windows' executable and live window icons to the packaged artwork."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import sys, struct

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
    assert expected[:2]==(size,size) and any(expected[2]) and extract(exe,size)==expected, f'Icon mismatch at {size}px'
print('PASS: executable matches the ICO at all sizes:',sizes)
if len(sys.argv)>2:
    hwnd=int(sys.argv[2])
    for kind in (0,1):
        handle=c.c_size_t()
        assert user.SendMessageTimeoutW(hwnd,0x7f,kind,0,2,3000,c.byref(handle)) and handle.value, 'Window icon missing'
        current=read_icon(handle.value)
        assert current==extract(art,current[0]), 'Window icon differs from artwork'
        print('PASS: running window',('small','large')[kind],'icon matches at',current[0],'px')
