"""Writes the full version into a .cia: python3 assets/tools/cia_version.py game.cia <number>
<number> = major * 1024 + minor * 16 + micro. "make cia" runs this after makerom, because
makerom v0.19.0 loses the middle part (V1.8.0 came out as 1.0.0). The console and the in-game
updater (source/update.c) both go by this number: it has to go up with every release."""
import sys

path, ver = sys.argv[1], int(sys.argv[2])
if not 0 < ver < 65536:
    sys.exit("cia_version: %d is not a 3DS version" % ver)
with open(path, "r+b") as f:
    head = f.read(0x20)
    size = lambda at: int.from_bytes(head[at:at + 4], "little")
    align = lambda n: (n + 63) & ~63
    ticket = align(size(0)) + align(size(8))
    tmd = ticket + align(size(12))
    # both start with a 0x140-byte RSA-2048 signature (type 0x00010004), then a header with the title id
    ids = []
    for part, id_at in ((ticket, 0x9C), (tmd, 0x4C)):
        f.seek(part)
        data = f.read(0x140 + 0xC4)
        if data[:4] != b"\0\1\0\4":
            sys.exit("cia_version: %s doesn't look like a .cia from makerom" % path)
        ids.append(data[0x140 + id_at:0x140 + id_at + 8])
    if ids[0] != ids[1]:
        sys.exit("cia_version: the ticket and the TMD in %s don't match" % path)
    for at in (ticket + 0x140 + 0xA6, tmd + 0x140 + 0x9C):
        f.seek(at)
        f.write(ver.to_bytes(2, "big"))
print("version .... %d.%d.%d" % (ver >> 10, ver >> 4 & 63, ver & 15))
