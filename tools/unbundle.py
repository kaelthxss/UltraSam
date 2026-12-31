#!/usr/bin/env python3
"""ULTRAKILL's bundles (Unity's UnityFS archives) unpacked into their files - the serialized files (CAB-...) and their
resources (.resS, .resource) - so our converters read them from the disk as they need them, not whole in memory.
UnityPy loads a bundle by unpacking every block of it into one piece of memory (twice over, joining them): the models'
bundle alone is 557 MB, and a step loading five bundles took 4 GB - too much for a player's PC running several steps
(the installer's build, tools/build_assets.py). A serialized file opened from the disk UnityPy reads lazily.

    <ukvenv>\\Scripts\\python.exe -I tools/unbundle.py <bundle> <out folder> [--list]

Block by block (each one decompressed, written where its bytes go and let go): memory stays a block's size. Handles
UnityFS 6-8 with blocks stored, LZ4 / LZ4HC or LZMA (Unity's: 5 bytes of properties, then raw LZMA1).
"""
import argparse
import lzma
import struct
import sys
from pathlib import Path


def read_cstr(f):
    out = bytearray()
    while True:
        c = f.read(1)
        if not c or c == b"\0":
            return out.decode("utf-8", "replace")
        out += c


def decompress(data, size, flags):
    kind = flags & 0x3F
    if kind == 0:
        return data
    if kind in (2, 3):
        import lz4.block
        return lz4.block.decompress(data, uncompressed_size=size)
    if kind == 1:
        props, dict_size = data[0], struct.unpack_from("<I", data, 1)[0]
        lc, rest = props % 9, props // 9
        lp, pb = rest % 5, rest // 5
        dec = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[
            {"id": lzma.FILTER_LZMA1, "dict_size": dict_size, "lc": lc, "lp": lp, "pb": pb}])
        return dec.decompress(data[5:], max_length=size)
    raise ValueError(f"compression {kind} not known")


def header(f):
    if f.read(8) != b"UnityFS\0":
        raise ValueError("not a UnityFS bundle")
    version = struct.unpack(">I", f.read(4))[0]
    read_cstr(f)
    read_cstr(f)
    size, csize, usize, flags = struct.unpack(">qIII", f.read(20))
    if version >= 7:
        f.seek((f.tell() + 15) // 16 * 16)
    if flags & 0x80:
        here = f.tell()
        f.seek(size - csize)
        info = f.read(csize)
        f.seek(here)
    else:
        info = f.read(csize)
    info = decompress(info, usize, flags)
    count = struct.unpack_from(">i", info, 16)[0]
    blocks, at = [], 20
    for _ in range(count):
        blocks.append(struct.unpack_from(">IIH", info, at))
        at += 10
    nodes_n = struct.unpack_from(">i", info, at)[0]
    at += 4
    nodes = []
    for _ in range(nodes_n):
        off, sz, fl = struct.unpack_from(">qqI", info, at)
        at += 20
        end = info.index(b"\0", at)
        nodes.append((off, sz, fl, info[at:end].decode("utf-8", "replace")))
        at = end + 1
    if flags & 0x200:
        f.seek((f.tell() + 15) // 16 * 16)
    return blocks, nodes


def unbundle(src: Path, out: Path):
    """the bundle's files into out (each under its own name); returns their names"""
    out.mkdir(parents=True, exist_ok=True)
    with open(src, "rb") as f:
        blocks, nodes = header(f)
        files = [open(out / Path(n[3]).name, "wb") for n in nodes]
        try:
            pos = 0
            for usize, csize, flags in blocks:
                data = decompress(f.read(csize), usize, flags)
                end = pos + len(data)
                for (off, sz, _fl, _name), fo in zip(nodes, files):
                    a, b = max(pos, off), min(end, off + sz)
                    if a < b:
                        fo.seek(a - off)
                        fo.write(data[a - pos:b - pos])
                pos = end
        finally:
            for fo in files:
                fo.close()
    return [Path(n[3]).name for n in nodes]


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("bundle")
    ap.add_argument("out")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args(argv)
    if a.list:
        with open(a.bundle, "rb") as f:
            blocks, nodes = header(f)
        kinds = sorted({b[2] & 0x3F for b in blocks})
        print(f"{len(blocks)} blocks (compression {kinds}), {sum(b[0] for b in blocks)} bytes unpacked")
        for n in nodes:
            print(f"  {n[3]}: {n[1]} bytes")
        return 0
    for name in unbundle(Path(a.bundle), Path(a.out)):
        print(name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
