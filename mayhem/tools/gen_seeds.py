#!/usr/bin/env python3
"""Generate the small synthetic seeds committed under mayhem/<target>/testsuite.

The upstream tree ships .dff and .tga samples (copied as seeds) but no TXD, ANM/SKA, UV-anim or BMP
files, so this writes minimal valid ones following the readers in src/ (texture.cpp + d3d/d3d8.cpp,
anim.cpp + hanim.cpp, uvanim.cpp, bmp.cpp). Run: python3 -I mayhem/tools/gen_seeds.py <mayhem dir>.
"""
import os
import struct
import sys

LIBID = 0x1803FFFF  # RW 3.6.0.3, build 0xFFFF (libraryIDPack)
ID_STRUCT, ID_EXTENSION = 0x01, 0x03
ID_TEXTURENATIVE, ID_TEXDICTIONARY = 0x15, 0x16
ID_ANIMANIMATION, ID_UVANIMDICT = 0x1B, 0x2B


def chunk(cid, body):
    return struct.pack('<III', cid, len(body), LIBID) + body


def d3d8_texture(name, w, h, fmt, depth, pixels, palette=b''):
    s = struct.pack('<II', 8, 0x1106)  # platform D3D8, filter/addressing
    s += name.encode().ljust(32, b'\0') + b''.ljust(32, b'\0')
    s += struct.pack('<IiHHBBBB', fmt, 0, w, h, depth, 1, 4, 0)
    s += palette
    s += struct.pack('<I', len(pixels)) + pixels
    return chunk(ID_TEXTURENATIVE, chunk(ID_STRUCT, s) + chunk(ID_EXTENSION, b''))


def txd(textures):
    body = chunk(ID_STRUCT, struct.pack('<hh', len(textures), 1)) + b''.join(textures)
    return chunk(ID_TEXDICTIONARY, body + chunk(ID_EXTENSION, b''))


def hanim_frames(n):
    out = b''
    for i in range(n):
        prev = 0 if i < 2 else i - 2
        out += struct.pack('<f4f3fi', float(i // 2), 0, 0, 0, 1, float(i), 0, 0, prev * 0x24)
    return out


def anm(n=4):
    body = struct.pack('<iiiif', 0x100, 1, n, 0, float(n // 2 - 1)) + hanim_frames(n)
    return chunk(ID_ANIMANIMATION, body)


def ska(n=4):
    out = struct.pack('<iif', n, 0, float(n // 2 - 1))
    for i in range(n):
        prev = 0 if i < 2 else i - 2
        out += struct.pack('<4f3ffi', 0, 0, 0, 1, float(i), 0, 0, float(i // 2), prev * 0x24)
    return out


def uvanim_dict(n=2):
    anims = b''
    for k in range(n):
        body = struct.pack('<iiiif', 0x100, 0x1C0, 2, 0, 1.0)
        body += struct.pack('<i', 0) + ('uvanim%d' % k).encode().ljust(32, b'\0') + struct.pack('<8i', *range(8))
        body += struct.pack('<f6fi', 0.0, 1, 0, 0, 1, 0, 0, 0)
        body += struct.pack('<f6fi', 1.0, 1, 0, 0, 1, 0.5, 0.5, 0)
        anims += chunk(ID_ANIMANIMATION, body)
    return chunk(ID_UVANIMDICT, chunk(ID_STRUCT, struct.pack('<i', n)) + anims)


def bmp(w, h, bpp):
    pal = b''
    if bpp == 8:
        pal = b''.join(struct.pack('<BBBB', i, 255 - i, i // 2, 0) for i in range(256))
    stride = ((w * bpp // 8) + 3) & ~3
    rows = b''
    for y in range(h):
        if bpp == 8:
            row = bytes((x * 16 + y) & 0xFF for x in range(w))
        elif bpp == 24:
            row = b''.join(struct.pack('<BBB', x * 30, y * 30, 128) for x in range(w))
        else:
            row = b''.join(struct.pack('<BBBB', x * 30, y * 30, 128, 255) for x in range(w))
        rows += row.ljust(stride, b'\0')
    info = struct.pack('<IiiHHIIiiII', 40, w, h, 1, bpp, 0, len(rows), 2835, 2835, 256 if bpp == 8 else 0, 0)
    off = 14 + len(info) + len(pal)
    return b'BM' + struct.pack('<IHHI', off + len(rows), 0, 0, off) + info + pal + rows


def main(root):
    def put(target, name, data):
        d = os.path.join(root, target, 'testsuite')
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, name), 'wb') as f:
            f.write(data)

    px = bytes((i * 7) & 0xFF for i in range(4 * 4 * 4))
    pal = b''.join(struct.pack('<BBBB', i, i, 255 - i, 255) for i in range(256))
    put('txd', 'c8888.txd', txd([d3d8_texture('checker', 4, 4, 0x0500, 32, px)]))
    put('txd', 'pal8.txd', txd([d3d8_texture('paletted', 4, 4, 0x2500, 8, bytes(range(16)), pal),
                                d3d8_texture('second', 2, 2, 0x0600, 32, px[:16])]))
    put('anim', 'walk.anm', anm())
    put('anim', 'walk.ska', ska())
    put('uvanim', 'scroll.uva', uvanim_dict())
    put('bmp', 'rgb24.bmp', bmp(5, 3, 24))
    put('bmp', 'pal8.bmp', bmp(6, 4, 8))
    put('bmp', 'rgba32.bmp', bmp(4, 4, 32))


if __name__ == '__main__':
    main(sys.argv[1])
