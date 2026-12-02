#!/usr/bin/env python3
"""Check and inspect .XRP recordings (docs/XRP_FORMAT.md).

    xrp_tool.py info  <file.XRP>             header, chunks, CRC, frames, chapters
    xrp_tool.py frame <file.XRP> <n> [<m>]   the heads and sprites of frames n..m
    xrp_tool.py to-srp <file.XRP> <out.SRP>  the drawn part as a watch-only SWOS United .SRP
                                             (META FRMS SEEK CHAP, magic SWRP): a test of
                                             playback until SWOS United reads .XRP itself
"""
import struct
import sys
import zlib

HEADER = 32
DIR = 16


def load(path):
    data = open(path, "rb").read()
    magic = data[:4]
    if magic not in (b"SWXR", b"SWRP"):
        raise SystemExit("%s: not an .XRP/.SRP (magic %r)" % (path, magic))
    ver, flags, tick, quirks, pw, ph, frames, count = struct.unpack(">HHHHHHIH", data[4:22])
    crc = struct.unpack(">I", data[24:28])[0]
    calc = zlib.crc32(data[HEADER:]) & 0xFFFFFFFF
    chunks = {}
    order = []
    for i in range(count):
        fourcc, off, stored, raw = struct.unpack(">4sIII", data[HEADER + i * DIR:HEADER + (i + 1) * DIR])
        body = data[off:off + stored]
        if stored != raw:
            body = zlib.decompress(body, -15)
            assert len(body) == raw, (fourcc, len(body), raw)
        name = fourcc.decode()
        chunks[name] = body
        order.append((name, off, stored, raw))
    head = dict(magic=magic.decode(), version=ver, flags=flags, tick=tick, quirks=quirks,
                pitch=(pw, ph), frames=frames, crc_ok=crc == calc)
    return head, chunks, order


def frames(frms):
    o = 0
    while o < len(frms):
        n, cx, cy, g1, g2, crowd, minute, ad = struct.unpack(">HiiHHHHH", frms[o:o + 20])
        spr = [struct.unpack(">Hhh", frms[o + 20 + 6 * i:o + 26 + 6 * i]) for i in range(n)]
        yield dict(off=o, camera=(cx >> 16, cy >> 16), goals=(g1, g2), crowd=crowd, minute=minute,
                   ad=ad, sprites=spr)
        o += 20 + 6 * n


def meta_info(m):
    ver, width, flags, height, utc = struct.unpack(">HHHHI", m[:12])
    build = m[12:44].split(b"\0")[0].decode("latin-1")
    s1, s2, pitch, maxsub = struct.unpack(">HHHH", m[44:52])
    name = m[54:94].split(b"\0")[0].decode("latin-1")
    rnd = m[94:134].split(b"\0")[0].decode("latin-1")
    t1 = m[134 + 22:134 + 39].split(b"\0")[0].decode("latin-1")
    t2 = m[134 + 1018 + 22:134 + 1018 + 39].split(b"\0")[0].decode("latin-1")
    return ("META v%d width %d flags %d height %d build %r\n  %s %d-%d %s  (%s / %s) pitch 0x%04X subs %d"
            % (ver, width, flags, height, build, t1, s1, s2, t2, name, rnd, pitch, maxsub))


def cmd_info(path):
    head, chunks, order = load(path)
    print(head)
    for name, off, stored, raw in order:
        print("  %s @%d stored %d raw %d" % (name, off, stored, raw))
    print(meta_info(chunks["META"]))
    fr = list(frames(chunks["FRMS"]))
    print("FRMS: %d frames (header says %d), sprites per frame %d..%d"
          % (len(fr), head["frames"], min(len(f["sprites"]) for f in fr), max(len(f["sprites"]) for f in fr)))
    imgs = sorted({s[0] for f in fr for s in f["sprites"]})
    print("  images %d..%d (%d distinct), final goals %s, last minute %d"
          % (imgs[0], imgs[-1], len(imgs), fr[-1]["goals"], fr[-1]["minute"]))
    c = chunks["CHAP"]
    n = struct.unpack(">I", c[:4])[0]
    for i in range(n):
        f, kind, team, value = struct.unpack(">IBBH", c[4 + 8 * i:12 + 8 * i])
        print("  chapter frame %d kind %d team %d value %d" % (f, kind, team, value))
    if "XPAD" in chunks:
        p = chunks["XPAD"]
        assert len(p) == 24 * len(fr), (len(p), len(fr))
        pressed = sum(1 for i in range(len(fr)) if struct.unpack(">H", p[24 * i:24 * i + 2])[0])
        print("XPAD: %d frames, user 0 pressed something on %d" % (len(p) // 24, pressed))


def cmd_frame(path, a, b):
    _, chunks, _ = load(path)
    for i, f in enumerate(frames(chunks["FRMS"])):
        if a <= i <= b:
            print(i, {k: v for k, v in f.items() if k != "sprites"})
            print("   ", f["sprites"])


def cmd_to_srp(path, out):
    _, chunks, _ = load(path)
    keep = [("META", False), ("FRMS", True), ("SEEK", False), ("CHAP", False)]
    bodies = []
    for name, compress in keep:
        raw = chunks[name]
        stored = raw
        if compress and len(raw) > 256:
            c = zlib.compressobj(9, zlib.DEFLATED, -15)
            packed = c.compress(raw) + c.flush()
            if len(packed) < len(raw):
                stored = packed
        bodies.append((name, stored, len(raw)))
    data = open(path, "rb").read()
    head = bytearray(data[:HEADER])
    head[0:4] = b"SWRP"
    struct.pack_into(">H", head, 20, len(bodies))
    off = HEADER + DIR * len(bodies)
    dirs = b""
    payload = b""
    for name, stored, raw in bodies:
        dirs += struct.pack(">4sIII", name.encode(), off, len(stored), raw)
        payload += stored
        off += len(stored)
    rest = dirs + payload
    struct.pack_into(">I", head, 24, zlib.crc32(rest) & 0xFFFFFFFF)
    open(out, "wb").write(bytes(head) + rest)
    print("wrote", out)


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    cmd, path = sys.argv[1], sys.argv[2]
    if cmd == "info":
        cmd_info(path)
    elif cmd == "frame":
        a = int(sys.argv[3])
        cmd_frame(path, a, int(sys.argv[4]) if len(sys.argv) > 4 else a)
    elif cmd == "to-srp":
        cmd_to_srp(path, sys.argv[3])
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
