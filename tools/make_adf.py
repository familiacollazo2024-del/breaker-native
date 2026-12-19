#!/usr/bin/env python
"""Build a bootable 880K Amiga ADF holding one executable.

Writes an FFS (DOS\\1) floppy image: boot block, root block, bitmap,
the file itself and an s/startup-sequence that runs it. Kickstart 2.0
and up carry FFS in ROM, so an A1200 boots this straight off DF0.

No AmigaDOS tooling is needed and none is installed here; the layout
below is the standard one, and verify_adf.py reads the image back the
long way round to prove it.
"""
import datetime
import struct
import sys

BSIZE = 512
NBLOCKS = 1760                  # 880K
ROOT = 880
BITMAP = 881
HT_SIZE = 72                    # hash table entries in root and dirs
TABLE_END = 308                 # last data-block slot in a header block

T_HEADER, T_LIST = 2, 16
ST_ROOT, ST_USERDIR, ST_FILE = 1, 2, -3


def be32(v):
    return struct.pack(">I", v & 0xFFFFFFFF)


def put32(b, off, v):
    b[off:off + 4] = be32(v)


def get32(b, off):
    return struct.unpack(">I", bytes(b[off:off + 4]))[0]


def set_checksum(b, off=20):
    """Block checksum: the 128 longwords must sum to zero."""
    put32(b, off, 0)
    s = 0
    for i in range(0, BSIZE, 4):
        s = (s + get32(b, i)) & 0xFFFFFFFF
    put32(b, off, -s)


def boot_checksum(boot):
    """Boot block checksum: ones-complement end-around-carry sum."""
    boot[4:8] = b"\0\0\0\0"
    s = 0
    for i in range(0, 1024, 4):
        s += struct.unpack(">I", bytes(boot[i:i + 4]))[0]
        if s > 0xFFFFFFFF:
            s = (s & 0xFFFFFFFF) + 1
    return (~s) & 0xFFFFFFFF


def put_bcpl(b, off, name, cap=30):
    raw = name.encode("latin-1")[:cap]
    b[off] = len(raw)
    b[off + 1:off + 1 + len(raw)] = raw


def hash_name(name):
    h = len(name)
    for c in name.upper():
        h = (h * 13 + ord(c)) & 0x7FF
    return h % HT_SIZE


def amiga_date(when):
    """Days since 1978-01-01, minutes past midnight, ticks of 1/50 s."""
    epoch = datetime.date(1978, 1, 1)
    days = (when.date() - epoch).days
    mins = when.hour * 60 + when.minute
    ticks = when.second * 50 + when.microsecond // 20000
    return days, mins, ticks


# The standard AmigaDOS boot code: find dos.library among the ROM
# residents and hand control to its RT_INIT, which mounts the disk and
# runs s/startup-sequence. Byte 3 of the signature is 1 for FFS.
BOOT_CODE = bytes([
    0x43, 0xFA, 0x00, 0x18,        # lea.l   24(pc),a1   ; "dos.library"
    0x4E, 0xAE, 0xFF, 0xA0,        # jsr     -96(a6)     ; FindResident
    0x4A, 0x80,                    # tst.l   d0
    0x67, 0x0A,                    # beq.s   fail
    0x20, 0x40,                    # movea.l d0,a0
    0x20, 0x68, 0x00, 0x16,        # movea.l 22(a0),a0   ; RT_INIT
    0x70, 0x00,                    # moveq   #0,d0
    0x4E, 0x75,                    # rts
    0x70, 0xFF,                    # fail: moveq #-1,d0
    0x60, 0xFA,                    # bra.s   -6          ; to the rts
]) + b"dos.library\0"


class Disk(object):
    def __init__(self, volume, when):
        self.blocks = [bytearray(BSIZE) for _ in range(NBLOCKS)]
        self.used = set([0, 1, ROOT, BITMAP])
        self.volume = volume
        self.date = amiga_date(when)
        self._next = 882

    def alloc(self):
        """Blocks after the root first, then the ones before it."""
        while self._next < NBLOCKS and self._next in self.used:
            self._next += 1
        if self._next < NBLOCKS:
            self.used.add(self._next)
            return self._next
        for n in range(2, ROOT):
            if n not in self.used:
                self.used.add(n)
                return n
        raise RuntimeError("disk full")

    # -- directory entries ------------------------------------------
    def link(self, dir_block, name, block):
        """Put `block` in `dir_block`'s hash table, chaining on collision.

        The directory's own checksum has to be redone here: writing a
        hash slot changes the block. The v0.65 image shipped without
        this and AmigaDOS refused s with a checksum error on block
        1189 - the root got away with it only because finish() happens
        to checksum it after every link.
        """
        slot = 24 + 4 * hash_name(name)
        head = get32(self.blocks[dir_block], slot)
        if head == 0:
            put32(self.blocks[dir_block], slot, block)
            set_checksum(self.blocks[dir_block])
            return
        cur = head
        while True:
            nxt = get32(self.blocks[cur], 496)
            if nxt == 0:
                put32(self.blocks[cur], 496, block)
                set_checksum(self.blocks[cur])
                return
            cur = nxt

    def write_file(self, parent, name, data):
        days, mins, ticks = self.date
        nblocks = (len(data) + BSIZE - 1) // BSIZE
        data_blocks = [self.alloc() for _ in range(nblocks)]
        for i, blk in enumerate(data_blocks):
            chunk = data[i * BSIZE:(i + 1) * BSIZE]
            self.blocks[blk][0:len(chunk)] = chunk

        header = self.alloc()
        # The table in a header block holds 72 entries, so a longer file
        # continues in extension blocks. Every block of the chain is
        # built the same way; only the first carries the file's name.
        chain = [header] + [self.alloc()
                            for _ in range((nblocks - 1) // HT_SIZE
                                           if nblocks else 0)]
        for idx, blk in enumerate(chain):
            b = self.blocks[blk]
            part = data_blocks[idx * HT_SIZE:(idx + 1) * HT_SIZE]
            put32(b, 0, T_HEADER if idx == 0 else T_LIST)
            put32(b, 4, blk)
            put32(b, 8, len(part))
            put32(b, 12, 0)
            put32(b, 16, 0)           # FFS leaves first_data at zero
            # The slots fill from the end of the table backwards.
            for i, d in enumerate(part):
                put32(b, TABLE_END - 4 * i, d)
            put32(b, 500, parent if idx == 0 else header)
            put32(b, 504, chain[idx + 1] if idx + 1 < len(chain) else 0)
            put32(b, 508, ST_FILE)
            if idx == 0:
                put32(b, 320, 0)      # protect: rwed all allowed
                put32(b, 324, len(data))
                put32(b, 420, days)
                put32(b, 424, mins)
                put32(b, 428, ticks)
                put_bcpl(b, 432, name)
            set_checksum(b)
        self.link(parent, name, header)
        return header

    def make_dir(self, parent, name):
        days, mins, ticks = self.date
        blk = self.alloc()
        b = self.blocks[blk]
        put32(b, 0, T_HEADER)
        put32(b, 4, blk)
        put32(b, 420, days)
        put32(b, 424, mins)
        put32(b, 428, ticks)
        put_bcpl(b, 432, name)
        put32(b, 500, parent)
        put32(b, 508, ST_USERDIR)
        set_checksum(b)
        self.link(parent, name, blk)
        return blk

    # -- fixed blocks -----------------------------------------------
    def finish(self):
        days, mins, ticks = self.date
        r = self.blocks[ROOT]
        put32(r, 0, T_HEADER)
        put32(r, 12, HT_SIZE)
        put32(r, 312, 0xFFFFFFFF)     # bm_flag: the bitmap is valid
        put32(r, 316, BITMAP)
        for off in (420, 472, 484):
            put32(r, off, days)
            put32(r, off + 4, mins)
            put32(r, off + 8, ticks)
        put_bcpl(r, 432, self.volume)
        put32(r, 508, ST_ROOT)
        set_checksum(r)

        # One bit per block from block 2 up, set when the block is free,
        # least significant bit first.
        bm = self.blocks[BITMAP]
        for n in range(2, NBLOCKS):
            if n in self.used:
                continue
            i = n - 2
            off = 4 + 4 * (i // 32)
            put32(bm, off, get32(bm, off) | (1 << (i % 32)))
        set_checksum(bm, 0)

        boot = bytearray(1024)
        boot[0:4] = b"DOS\x01"
        put32(boot, 8, ROOT)
        boot[12:12 + len(BOOT_CODE)] = BOOT_CODE
        put32(boot, 4, boot_checksum(boot))
        self.blocks[0][:] = boot[0:BSIZE]
        self.blocks[1][:] = boot[BSIZE:1024]

    def image(self):
        return b"".join(bytes(b) for b in self.blocks)


def main():
    if len(sys.argv) != 4:
        sys.stderr.write("usage: make_adf.py <executable> <volume> <out.adf>\n")
        return 2
    exe_path, volume, out_path = sys.argv[1:4]
    with open(exe_path, "rb") as f:
        exe = f.read()
    name = exe_path.replace("\\", "/").rsplit("/", 1)[-1]

    # Booting straight into the game there is no SetPatch, so
    # graphics.library never hears that the machine has AGA and
    # Intuition refuses a six-bitplane screen. The game makes
    # SetChipRev() itself, which is the call SetPatch makes - but if a
    # machine still needs the real thing, dropping a copy of SetPatch
    # in the root of this disk is enough: the script picks it up and
    # skips it when it is not there. We cannot ship one; it is
    # Commodore's.
    startup = ("IF EXISTS SetPatch\n"
               "  SetPatch QUIET\n"
               "ENDIF\n"
               + name + "\n")
    disk = Disk(volume, datetime.datetime.now())
    disk.write_file(ROOT, name, exe)
    s_dir = disk.make_dir(ROOT, "s")
    disk.write_file(s_dir, "startup-sequence", startup.encode("latin-1"))
    disk.finish()

    img = disk.image()
    assert len(img) == NBLOCKS * BSIZE, len(img)
    with open(out_path, "wb") as f:
        f.write(img)
    free = NBLOCKS - len(disk.used)
    print("%s: %d bytes, %s on %s, %d blocks used, %d free (%d KB)"
          % (out_path, len(img), name, volume, len(disk.used), free,
             free * BSIZE // 1024))
    return 0


if __name__ == "__main__":
    sys.exit(main())
