import ctypes as c
import tempfile
import subprocess
from time import process_time_ns

from assets import FULL, SAMPLE, CAP, check_fit, original, encode, pack, np

U = c.c_uint32
P = c.c_void_p


def verify(lib, data, palettes):
    blob = pack(data, palettes)
    n = len(blob)//4
    src = (U*n).from_buffer_copy(blob)
    assert lib.n3_validate(src, n)
    assert not lib.n3_validate(c.byref(src, 1), n-1)
    for length in range(n):
        assert not lib.n3_validate(src, length)
    h, w = data.shape
    d = 4 + 8*len(palettes)
    for pos, invalid in [(0, 0), (1, 4097), (2, 241), (3, 0), (3, 3),
                         (d, 0), (d+1, 0xffffffff), (d+h, n-1)]:
        saved = src[pos]
        src[pos] = invalid
        assert not lib.n3_validate(src, n)
        src[pos] = saved
    if n > src[d]:
        pos = src[d]
        saved = src[pos]
        src[pos] = 0xffff0000
        assert not lib.n3_validate(src, n)
        src[pos] = saved
    out = (U*82)()
    for v, pal in enumerate(palettes):
        for y in reversed(range(h)):
            for x in range(0, w, 317):
                size = min(317, w-x)
                count = (size+3)//4
                c.memset(out, 0xaa, c.sizeof(out))
                palette = lib.n3_row(src, v, y, x, size, c.byref(out, 4), count)
                assert palette and c.string_at(palette, 32) == pal.tobytes()
                assert bytes(out)[4:4+count*4] == data[y,x:x+size].tobytes()+bytes(-size%4)
                assert out[0] == out[count+1] == 0xaaaaaaaa
    for args in [(0,h,0,1), (len(palettes),0,0,1), (0,0,0,321), (0,0,w,1),
                 (0,0,0xffffffff,2), (0,0,0,0)]:
        assert not lib.n3_row(src, *args, out, 80)
    assert not lib.n3_row(src, 0, 0, 0, 1, out, 0)
    assert not lib.n3_row(src, 0, 0, 0, 1, c.byref(out, 1), 80)
    start = process_time_ns()
    calls = lib.bench(src)
    return process_time_ns()-start, calls


with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-shared", "-fPIC", "-x", "c", "-", "-o", tmp+"/test.so"],
                   input=b"""
#include "row.c"
int bench(const volatile uint32_t *p) {
    unsigned calls = 0;
    uint32_t out[80];
    for (unsigned i = 0; i < 500; ++i)
        for (unsigned y = 0; y < p[2]; ++y)
            for (unsigned x = 0; x < p[1]; x += 320) {
                unsigned w = p[1]-x;
                n3_row(p, 0, y, x, w > 320 ? 320 : w, out, 80);
                ++calls;
            }
    return calls;
}
""", check=True)
    lib = c.CDLL(tmp+"/test.so")
    lib.n3_row.argtypes = [P, U, U, U, U, P, c.c_size_t]
    lib.n3_row.restype = P
    lib.n3_validate.argtypes = [P, c.c_size_t]
    lib.bench.argtypes = [P]
    check_fit(CAP-1, 1)
    try:
        check_fit(CAP, 1)
    except ValueError:
        pass
    else:
        raise AssertionError("overflow accepted")
    verify(lib, np.array([[0]*6, [0, 17, 0, 255, 0, 0]], "u1"), [np.arange(16, dtype="<u2")])
    for scale in (2, 4, 5):
        elapsed = calls = 0
        for name in SAMPLE:
            im = original(FULL/(name+".webp"), scale)
            path = FULL/("her-"+name+".webp")
            alt = original(path, scale) if path.exists() else None
            data, pals = encode(im, alt)
            assert pack(data, pals) == pack(*encode(im, alt))
            ns, n = verify(lib, data, pals)
            elapsed += ns
            calls += n
        print(f"{scale/2:g}x passed {calls} timed windows {elapsed/calls:.1f} ns/window")
