"""make_postfx.py: compiles ps3recomp/libs/video/postfx/postfx.hlsl into postfx_cso.h (one byte array per entry point), with the system's d3dcompiler_47."""
import ctypes, os, re, sys
R = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ps3recomp', 'libs', 'video', 'postfx'))
d = ctypes.WinDLL('d3dcompiler_47.dll')
def blob(p):
    v = ctypes.cast(ctypes.cast(p, ctypes.POINTER(ctypes.c_void_p))[0], ctypes.POINTER(ctypes.c_void_p))
    return ctypes.string_at(ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(v[3])(p), ctypes.WINFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p)(v[4])(p))
def comp(src, entry, target):
    b = ctypes.c_void_p(); e = ctypes.c_void_p(); s = src.encode()
    hr = d.D3DCompile(s, ctypes.c_size_t(len(s)), b'postfx', None, None, entry.encode(), target.encode(), 1 << 15, 0, ctypes.byref(b), ctypes.byref(e))   # O3
    if e: print(blob(e).decode('latin1'))
    if hr & 0x80000000: sys.exit('%s: 0x%08X' % (entry, hr & 0xFFFFFFFF))
    return blob(b)
E = [('cs_fxaa', 'cs_5_0'), ('cs_smaa_edges', 'cs_5_0'), ('cs_smaa_weights', 'cs_5_0'), ('cs_smaa_blend', 'cs_5_0'), ('cs_ao', 'cs_5_0'), ('cs_ao_blur', 'cs_5_0'), ('vs_full', 'vs_5_0'), ('ps_ao', 'ps_5_0')]
src = open(os.path.join(R, 'postfx.hlsl')).read(); o = ['/* made by infamous-recomp/tools/make_postfx.py from postfx.hlsl */']
for n, t in E:
    b = comp(src, n, t); o.append('static const unsigned char k_%s[] = {' % n); o += [','.join(str(x) for x in b[i:i + 48]) + ',' for i in range(0, len(b), 48)]; o.append('};'); print('%-16s %6d bytes' % (n, len(b)))
if '--test' in sys.argv: open(sys.argv[sys.argv.index('--test') + 1], 'wb').write(comp(src, 'cs_ao_show', 'cs_5_0'))
open(os.path.join(R, 'postfx_cso.h'), 'w', newline='\n').write('\n'.join(o) + '\n')
