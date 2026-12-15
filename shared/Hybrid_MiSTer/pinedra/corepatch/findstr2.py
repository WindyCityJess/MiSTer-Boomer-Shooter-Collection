import sys, re
PERM = [0, 20, 10, 30, 1, 21, 11, 31, 2, 22, 12, 32, 3, 23, 13, 33, 4, 24, 14, 34, 5, 25, 15, 35, 6, 26, 16, 36, 7, 27, 17, 37, 8, 28, 18, 38, 9, 29, 19, 39]
def logical(stored):            # the 40-bit init word of a row from its stored value
    v = ~stored & ((1 << 40) - 1); out = 0
    for bit in range(40):
        out |= ((v >> bit) & 1) << PERM[bit]
    return out
def blocks_of(path):
    blocks = {}
    for l in open(path):
        if l.startswith("s M10K") and ":RAM." in l:
            m = re.match(r"s (M10K\.\d+\.\d+):RAM\.(\d+) ([0-9a-f]+)\.([0-9a-f]+)", l)
            if m:
                blocks.setdefault(m.group(1), {})[int(m.group(2))] = int(m.group(3) + m.group(4), 16)
    return blocks
if __name__ == "__main__":
    target = sys.argv[2].encode()
    for name, rows in blocks_of(sys.argv[1]).items():
        words = [logical(rows.get(r, (1 << 40) - 1)) for r in range(256)]
        for width, per in ((10, 4), (20, 2), (40, 1), (5, 8)):
            for take in ("lo8", "skip"):
                data = bytearray()
                for w in words:
                    for i in range(per):
                        v = (w >> (width * i)) & ((1 << width) - 1)
                        if width == 5:
                            data.append(v)
                        else:
                            data.append(v & 0xff)
                            if width >= 20: data.append((v >> (10 if take == "skip" else 8)) & 0xff)
                            if width == 40: data.append((v >> (20 if take == "skip" else 16)) & 0xff); data.append((v >> (30 if take == "skip" else 24)) & 0xff)
                if target in bytes(data):
                    print(name, width, take, "at", bytes(data).find(target)); print(bytes(data)[:80])
