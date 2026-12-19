#!/usr/bin/env python3
"""xex_unpack.py <default.xex> <out folder> [--openssl <path>]

Unpacks an Xbox 360 executable (XEX2) of the player's own game into its plain PowerPC program image, for a look
at what the program is (its imports, its text, its data) and as the input of a static recompilation.

Writes <out>/image.bin (the PE image as it is loaded at its base address), <out>/xex_info.txt (base, entry point,
sections of the PE header, the imported libraries and how many functions of each) and <out>/strings.txt (the
image's readable text).

A retail executable's data is AES-128-CBC encrypted with a key of its own, itself encrypted with the console
family's well-known retail key; "basic" compression is plain blocks with runs of zeros left out. The AES is done by
the openssl program (Python has none built in). Compressed ("normal", LZX) executables are not handled.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""
import struct, subprocess, sys
from pathlib import Path

RETAIL_KEY = bytes.fromhex("20B185A59D28FDC340583FBB0896BF91")


def aes_cbc_decrypt(openssl, key, data):
    data = data[:len(data) // 16 * 16]
    done = subprocess.run([openssl, "enc", "-d", "-aes-128-cbc", "-nopad", "-K", key.hex(), "-iv", "00" * 16],
                          input=data, stdout=subprocess.PIPE, check=True)
    return done.stdout


def main():
    src, out = Path(sys.argv[1]), Path(sys.argv[2])
    openssl = sys.argv[sys.argv.index("--openssl") + 1] if "--openssl" in sys.argv else "openssl"
    out.mkdir(parents=True, exist_ok=True)
    d = src.read_bytes()
    magic, flags, pe_offset, _, security_offset, header_count = struct.unpack(">4sIIIII", d[:24])
    if magic != b"XEX2":
        sys.exit("not an XEX2 file")
    headers = {}
    for i in range(header_count):
        key, value = struct.unpack(">II", d[24 + i * 8:32 + i * 8])
        headers[key] = value
    info = ["file %s, %d bytes" % (src.name, len(d)), "module flags %08x, data at %#x, security info at %#x" % (flags, pe_offset, security_offset)]
    image_size = struct.unpack(">I", d[security_offset + 4:security_offset + 8])[0]
    load_address = struct.unpack(">I", d[security_offset + 0x110:security_offset + 0x114])[0]
    file_key = d[security_offset + 0x150:security_offset + 0x160]
    entry = headers.get(0x00010100, 0)
    info.append("image size %#x, load address %#x, entry point %#x" % (image_size, load_address, entry))

    # file format info: encryption, compression and the blocks
    ff = headers[0x000003FF]
    ff_size, encryption, compression = struct.unpack(">IHH", d[ff:ff + 8])
    info.append("encryption %d (1 = AES), compression %d (1 = basic, 2 = normal/LZX)" % (encryption, compression))
    data = d[pe_offset:]
    if encryption:
        session = aes_cbc_decrypt(openssl, RETAIL_KEY, file_key)
        data = aes_cbc_decrypt(openssl, session, data)
    if compression == 1:
        image = bytearray()
        at = 0
        for i in range((ff_size - 8) // 8):
            size, zeros = struct.unpack(">II", d[ff + 8 + i * 8:ff + 16 + i * 8])
            image += data[at:at + size] + bytes(zeros)
            at += size
    elif compression == 0:
        image = bytearray(data)
    else:
        sys.exit("compression %d is not handled" % compression)
    image = image.ljust(image_size, b"\0")
    (out / "image.bin").write_bytes(image)
    if image[:2] != b"MZ":
        info.append("WARNING: the image does not start with MZ (wrong key?)")
    else:
        pe = struct.unpack("<I", image[0x3C:0x40])[0]
        sections = struct.unpack("<H", image[pe + 6:pe + 8])[0]
        opt_size = struct.unpack("<H", image[pe + 20:pe + 22])[0]
        table = pe + 24 + opt_size
        info.append("PE sections:")
        for i in range(sections):
            s = image[table + i * 40:table + i * 40 + 40]
            name = s[:8].rstrip(b"\0").decode("latin1")
            vsize, vaddr, rsize, raddr = struct.unpack("<IIII", s[8:24])
            chars = struct.unpack("<I", s[36:40])[0]
            info.append("  %-8s address %#010x size %#9x  flags %08x%s" % (name, load_address + vaddr, vsize, chars,
                                                                           " code" if chars & 0x20 else ""))

    # imports: library names, then per library a record with its count of entries
    imp = headers.get(0x000103FF)
    if imp:
        size, names_size, lib_count = struct.unpack(">III", d[imp:imp + 12])
        names = d[imp + 12:imp + 12 + names_size].split(b"\0")
        names = [n.decode("latin1") for n in names if n]
        at = imp + 12 + names_size
        info.append("imports:")
        for i in range(lib_count):
            rec_size = struct.unpack(">I", d[at:at + 4])[0]
            name_index, count = struct.unpack(">HH", d[at + 0x24:at + 0x28])
            info.append("  %-16s %4d entries (functions and variables, two entries per function)" % (names[name_index] if name_index < len(names) else "?", count))
            at += rec_size
    (out / "xex_info.txt").write_text("\n".join(info) + "\n")
    print("\n".join(info))

    # readable text
    strings, run = [], bytearray()
    for b in image:
        if 32 <= b < 127:
            run.append(b)
        else:
            if len(run) >= 6:
                strings.append(run.decode("latin1"))
            run = bytearray()
    (out / "strings.txt").write_text("\n".join(strings) + "\n", encoding="utf-8")
    print("%d strings" % len(strings))


if __name__ == "__main__":
    main()
