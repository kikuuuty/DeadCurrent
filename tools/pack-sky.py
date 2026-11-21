"""Convert the CC0 Radiance panorama to little-endian RGB9E5 with a complete mip chain.
Offline, standard-library only: python tools/pack-sky.py input.hdr assets/dusk.sky
"""
import array
import math
import struct
import sys

with open(sys.argv[1], "rb") as f:
    while f.readline().strip():
        pass
    sy, height, sx, width = f.readline().split()
    assert (sy, sx) == (b"-Y", b"+X")
    w, h = int(width), int(height)
    pixels = array.array("f")
    brightest = (0, 0, 0)
    for y in range(h):
        assert f.read(4) == bytes((2, 2, w >> 8, w & 255))
        planes = []
        for c in range(4):
            row = bytearray()
            while len(row) < w:
                n = f.read(1)[0]
                assert n
                row.extend(f.read(1) * (n - 128) if n > 128 else f.read(n))
            planes.append(row)
        for x, (r, g, b, e) in enumerate(zip(*planes)):
            scale = 2.0 ** (e - 136)
            brightest = max(brightest, ((r + g + b) * scale, x, y))
            pixels.extend((r * scale, g * scale, b * scale))
print("sun uv:", brightest[1] / w, brightest[2] / h)
with open(sys.argv[2], "wb") as f:
    f.write(struct.pack("<4sIII", b"SKY1", w, h, w.bit_length()))
    while True:
        packed = array.array("I")
        for i in range(0, len(pixels), 3):
            r, g, b = pixels[i:i+3]
            e = min(31, max(0, math.frexp(max(r, g, b))[1] + 15))
            s = 2.0 ** (24-e)
            packed.append((e << 27) | (min(511, round(b*s)) << 18) |
                          (min(511, round(g*s)) << 9) | min(511, round(r*s)))
        packed.tofile(f)
        if w == 1 and h == 1:
            break
        small = array.array("f")
        for y in range(max(1,h//2)):
            for x in range(max(1,w//2)):
                i=(2*y*w+2*x)*3
                for c in range(3):
                    j=i+c
                    small.append(.25*(pixels[j]+pixels[j+3]+pixels[min(h-1,2*y+1)*w*3+6*x+c]+pixels[min(h-1,2*y+1)*w*3+6*x+3+c]))
        pixels, w, h = small, max(1,w//2), max(1,h//2)
