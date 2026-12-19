#!/usr/bin/env python
"""Read an ADF back the long way round and prove it holds the file.

Nothing here shares code with make_adf.py on purpose: it walks the
image the way AmigaDOS would - boot block, root block, hash chains,
header and extension blocks - and compares the bytes it recovers with
the file on disk.
"""
import struct
import sys

BSIZE = 512
NBLOCKS = 1760
HT_SIZE = 72
TABLE_END = 308

fails = []


def check(ok, what):
    print(("  ok   " if ok else "  FAIL ") + what)
    if not ok:
        fails.append(what)


def u32(b, off):
    return struct.unpack(">I", b[off:off + 4])[0]


def s32(b, off):
    return struct.unpack(">i", b[off:off + 4])[0]


def blk(img, n):
    return img[n * BSIZE:(n + 1) * BSIZE]


def sum_zero(b):
    s = 0
    for i in range(0, BSIZE, 4):
        s = (s + u32(b, i)) & 0xFFFFFFFF
    return s == 0


def name_of(b):
    n = b[432]
    return b[433:433 + n].decode("latin-1")


def hash_name(name):
    h = len(name)
    for c in name.upper():
        h = (h * 13 + ord(c)) & 0x7FF
    return h % HT_SIZE


def lookup(img, dir_block, name):
    """Walk the hash slot and its chain, as the filesystem does."""
    cur = u32(blk(img, dir_block), 24 + 4 * hash_name(name))
    while cur:
        b = blk(img, cur)
        if name_of(b).upper() == name.upper():
            return cur
        cur = u32(b, 496)
    return 0


def read_file(img, header):
    """Follow the header and its extension blocks, in table order."""
    data, seen = bytearray(), set()
    cur = header
    while cur:
        if cur in seen:
            raise RuntimeError("extension chain loops at %d" % cur)
        seen.add(cur)
        b = blk(img, cur)
        for i in range(u32(b, 8)):
            data += blk(img, u32(b, TABLE_END - 4 * i))
        cur = u32(b, 504)
    return bytes(data[:u32(blk(img, header), 324)])


def main():
    if len(sys.argv) != 3:
        sys.stderr.write("usage: verify_adf.py <image.adf> <executable>\n")
        return 2
    with open(sys.argv[1], "rb") as f:
        img = f.read()
    with open(sys.argv[2], "rb") as f:
        exe = f.read()
    name = sys.argv[2].replace("\\", "/").rsplit("/", 1)[-1]

    print("boot block")
    check(len(img) == NBLOCKS * BSIZE, "image is 880K (%d bytes)" % len(img))
    check(img[0:3] == b"DOS", "signature is DOS")
    check(img[3] == 1, "flag 1: FFS, which Kickstart 2.0 and up have in ROM")
    s = 0
    for i in range(0, 1024, 4):
        s += u32(img, i)
        if s > 0xFFFFFFFF:
            s = (s & 0xFFFFFFFF) + 1
    check(s == 0xFFFFFFFF, "boot checksum sums to all ones")
    root = u32(img, 8)
    check(root == 880, "root block is 880")
    check(img[16:20] == bytes([0x4E, 0xAE, 0xFF, 0xA0]),
          "boot code calls FindResident")
    # Follow the lea.l d16(pc),a1 the way the 68000 would, rather than
    # trusting a byte count of mine: pc is past the extension word.
    check(img[12:14] == bytes([0x43, 0xFA]), "boot code starts with lea pc,a1")
    target = 14 + struct.unpack(">h", img[14:16])[0]
    check(img[target:target + 12] == b"dos.library\0",
          "the lea at 12 points at dos.library, %d bytes in" % target)

    print("root block")
    r = blk(img, root)
    check(u32(r, 0) == 2, "type is T_HEADER")
    check(s32(r, 508) == 1, "secondary type is ST_ROOT")
    check(sum_zero(r), "checksum sums to zero")
    check(u32(r, 12) == HT_SIZE, "hash table is 72 entries")
    print("       volume name: %s" % name_of(r))
    bitmap = u32(r, 316)
    check(u32(r, 312) == 0xFFFFFFFF, "bitmap flag says the bitmap is valid")

    print("the executable")
    header = lookup(img, root, name)
    check(header != 0, "%s is found through the root hash table" % name)
    if header:
        h = blk(img, header)
        check(sum_zero(h), "file header checksum sums to zero")
        check(s32(h, 508) == -3, "secondary type is ST_FILE")
        check(u32(h, 500) == root, "its parent is the root")
        check(u32(h, 320) == 0, "protection allows read, write, execute")
        size = u32(h, 324)
        check(size == len(exe), "size is %d bytes, as on disk" % size)
        got = read_file(img, header)
        check(got == exe, "every byte read back matches the executable")
        check(got[0:4] == bytes([0, 0, 3, 0xF3]), "it starts with hunk magic")

    print("the startup sequence")
    s_dir = lookup(img, root, "s")
    check(s_dir != 0, "s is found in the root")
    if s_dir:
        check(s32(blk(img, s_dir), 508) == 2, "s is a directory")
        ss = lookup(img, s_dir, "startup-sequence")
        check(ss != 0, "startup-sequence is found in s")
        if ss:
            text = read_file(img, ss).decode("latin-1")
            lines = [ln.strip() for ln in text.split("\n") if ln.strip()]
            check(lines and lines[-1] == name,
                  "its last line runs %s (reads %r)" % (name, lines[-1:]))
            check("SetPatch" in text and "IF EXISTS" in text,
                  "it runs a SetPatch dropped in the root, if there is one")

    # Every structural block the image reaches must checksum, not just
    # the few named above: AmigaDOS reads them all, and a directory
    # whose hash table was written after its checksum fails at boot
    # while a check that skips it passes. That is exactly what shipped
    # in the v0.65 image, on block 1189.
    print("every structural block")
    struct_blocks, bad, seen_names = [], [], []

    def walk_dir(d, label):
        struct_blocks.append((d, label))
        b = blk(img, d)
        for i in range(HT_SIZE):
            cur = u32(b, 24 + 4 * i)
            while cur:
                cb = blk(img, cur)
                nm = name_of(cb)
                seen_names.append(label + "/" + nm)
                st = s32(cb, 508)
                if st == 2:
                    walk_dir(cur, label + "/" + nm)
                else:
                    chain = cur
                    while chain:
                        struct_blocks.append((chain, label + "/" + nm))
                        chain = u32(blk(img, chain), 504)
                cur = u32(cb, 496)

    walk_dir(root, "")
    struct_blocks.append((bitmap, "bitmap"))
    for n, label in struct_blocks:
        b = blk(img, n)
        off = 0 if n == bitmap else 20
        s2 = 0
        for i in range(0, BSIZE, 4):
            s2 = (s2 + u32(b, i)) & 0xFFFFFFFF
        if s2 != 0:
            bad.append("%d (%s)" % (n, label or "root"))
    check(not bad, "all %d checksum (bad: %s)"
          % (len(struct_blocks), ", ".join(bad) if bad else "none"))
    print("       reached: %s" % ", ".join(seen_names))

    print("the bitmap")
    bm, free_bits, bad = blk(img, bitmap), set(), 0
    check(sum_zero(bm), "bitmap checksum sums to zero")
    for n in range(2, NBLOCKS):
        i = n - 2
        if u32(bm, 4 + 4 * (i // 32)) & (1 << (i % 32)):
            free_bits.add(n)
    # Every block the file chains reach must be marked taken.
    reached = set([0, 1, root, bitmap])
    for start, who in ((header, name), (s_dir, "s")):
        if start:
            reached.add(start)
    cur = header
    while cur:
        reached.add(cur)
        b = blk(img, cur)
        for i in range(u32(b, 8)):
            reached.add(u32(b, TABLE_END - 4 * i))
        cur = u32(b, 504)
    ss = lookup(img, s_dir, "startup-sequence") if s_dir else 0
    if ss:
        reached.add(ss)
        for i in range(u32(blk(img, ss), 8)):
            reached.add(u32(blk(img, ss), TABLE_END - 4 * i))
    for n in reached:
        if n in free_bits:
            bad += 1
    check(bad == 0, "no block in use is marked free")
    print("       %d blocks in use, %d free (%d KB)"
          % (NBLOCKS - len(free_bits), len(free_bits),
             len(free_bits) * BSIZE // 1024))

    print("")
    if fails:
        print("FAILED: %d check(s)" % len(fails))
        return 1
    print("adf verify: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
