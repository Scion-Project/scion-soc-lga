#!/usr/bin/env python3
"""
Wrap a stock Android kernel as the chooser's segment (segment.h), ready to go in the payload as "android-kernel".

  mksegment.py KERNEL -o FILE     KERNEL: the kernel as Android's boot image carries it (an LZ4 legacy frame; from
                                  the phone's own factory image: unpack boot.img, take its "kernel")
  mksegment.py --store IMAGE -o FILE
                                  a raw arm64 Image, wrapped as an LZ4 legacy frame of literals only (the tests' way
                                  to make one without an LZ4 tool)
  then: mkpayload.py ... android-kernel=FILE

The kernel is decoded here, with the same rules as the shim's decoder (lz4.c), to read its arm64 header and to refuse
on the host what the shim would refuse on the phone. Nothing of the kernel is changed: the segment's data is KERNEL's
bytes. The stock kernel is Google's and the phone owner's to supply; it is never part of this repository.
"""
import argparse
import struct
import sys

MAGIC, BLOCK = 0x184C2102, 8 << 20
SEED, MUL, MASK = 0xcbf29ce484222325, 0x00000100000001b3, (1 << 64) - 1


def csum64(data):
    h = SEED
    for i in range(0, len(data), 8):
        h = ((h ^ int.from_bytes(data[i:i + 8], 'little')) * MUL) & MASK
    return h ^ len(data)


def decode_block(s):
    out, i, n = bytearray(), 0, len(s)
    while i < n:
        tok = s[i]; i += 1
        lit, length = tok >> 4, tok & 15
        if lit == 15:
            while True:
                if i >= n:
                    raise ValueError('literal length runs out')
                b = s[i]; i += 1; lit += b
                if b != 255:
                    break
        if lit > n - i:
            raise ValueError('literals run out')
        out += s[i:i + lit]; i += lit
        if i == n:
            break
        if n - i < 2:
            raise ValueError('offset runs out')
        off = s[i] | s[i + 1] << 8; i += 2
        if length == 15:
            while True:
                if i >= n:
                    raise ValueError('match length runs out')
                b = s[i]; i += 1; length += b
                if b != 255:
                    break
        length += 4
        if off == 0 or off > len(out):
            raise ValueError('match before the start')
        for _ in range(length):
            out.append(out[-off])
    return bytes(out)


def decode(src):
    if len(src) < 8 or struct.unpack_from('<I', src)[0] != MAGIC:
        raise ValueError('not an LZ4 legacy frame')
    out, i = bytearray(), 4
    while i < len(src):
        if len(src) - i < 4:
            raise ValueError('a block size runs out')
        size = struct.unpack_from('<I', src, i)[0]; i += 4
        if size == 0 or size > len(src) - i:
            raise ValueError('a block runs past the end (bytes after the frame? cut them)')
        blk = decode_block(src[i:i + size])
        if len(blk) > BLOCK:
            raise ValueError('a block decodes to more than 8 MB')
        out += blk; i += size
    return bytes(out)


def store(image):
    """an LZ4 legacy frame of literal-only blocks"""
    out = struct.pack('<I', MAGIC)
    for at in range(0, len(image), BLOCK):
        chunk = image[at:at + BLOCK]
        n = len(chunk)
        tok = bytes([min(n, 15) << 4])
        if n >= 15:
            rest = n - 15
            tok += b'\xff' * (rest // 255) + bytes([rest % 255])
        out += struct.pack('<I', len(tok) + n) + tok + chunk
    return out


def segment(kernel):
    image = decode(kernel)
    if len(image) < 64 or image[56:60] != b'ARM\x64':
        raise ValueError('what decodes is not an arm64 Image')
    image_size, flags = struct.unpack_from('<QQ', image, 16)
    if flags & 1 or (flags >> 1) & 3 != 1 or not flags & 8:
        raise ValueError('the Image must be little endian, 4 KB pages, placeable anywhere (flags %#x)' % flags)
    if image_size < len(image) or image_size > 256 << 20:
        raise ValueError('image_size %#x against %#x decoded' % (image_size, len(image)))
    head = b'TGLLNX01' + struct.pack('<QQQQQ', len(kernel), len(image), image_size, flags, csum64(kernel))
    return head + struct.pack('<QQ', csum64(head), 0) + kernel


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('kernel', nargs='?')
    ap.add_argument('--store')
    ap.add_argument('-o', '--output', required=True)
    a = ap.parse_args()
    if bool(a.kernel) == bool(a.store):
        sys.exit('mksegment.py: one of KERNEL or --store IMAGE')
    try:
        data = store(open(a.store, 'rb').read()) if a.store else open(a.kernel, 'rb').read()
        seg = segment(data)
    except ValueError as e:
        sys.exit('mksegment.py: %s' % e)
    open(a.output, 'wb').write(seg)
    print('%s: %d bytes' % (a.output, len(seg)))
