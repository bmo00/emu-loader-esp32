#!/usr/bin/env python3
"""Writes the zip files of the PC tests (tests/run.sh) into a folder.

Usage: make_zips.py FOLDER

The files: two images (image.bin, other.bin), a stored zip, a deflated zip with two images, a zip
whose end record is not in the last 1 KB, a zip with the "encrypted" flag set and a file that is not
a zip. And, for the custom ROMs, something that passes for the 48 BASIC of the Spectrum 128K, that of the
+2, and both deflated (basic48.rom, plus2.rom, *.deflate).
"""

from __future__ import annotations  # type hints of Python 3.10 in the Python 3.8 of ESP-IDF 4.4

import random
import sys
import zipfile
import zlib
from pathlib import Path

IMAGE_SIZE = 300000  # longer than the 32 KB window of deflate
SEED = 7  # the same files on every run


def image_data(rnd: random.Random) -> bytes:
    """Data that compresses, but not to nothing: mostly text of the emulators, some random bytes."""
    return bytes(
        rnd.choice(b"ESPectrum CPCESP MSPX \x00\xff") if i % 5 else rnd.randrange(256)
        for i in range(IMAGE_SIZE)
    )


def basic48(rnd: random.Random) -> bytes:
    """What the loader looks for (main/card/customrom.h): its start, the texts the +2 changes and its CRC32."""
    rom = bytearray(rnd.choice(b"\xcd\x21\xc9 BASIC") for _ in range(0x4000))
    rom[:8] = bytes.fromhex("f3af11ffffc3cb11")
    rom[0x9A2 : 0x9A2 + 22] = b"Start tape, then press"
    rom[0x1540 : 0x1540 + 21] = b"Sinclair Research Lt\xe4"
    # the last 4 bytes that give the CRC32, which is worked out backwards
    table = [zlib.crc32(bytes([i])) ^ zlib.crc32(b"\0") for i in range(256)]
    want = 0xB96A36BE ^ 0xFFFFFFFF
    for _ in range(4):
        i = next(i for i in range(256) if table[i] >> 24 == want >> 24)
        want = ((want ^ table[i]) << 8 | i) & 0xFFFFFFFF
    rom[-4:] = (want ^ zlib.crc32(rom[:-4]) ^ 0xFFFFFFFF).to_bytes(4, "little")
    assert zlib.crc32(rom) == 0xB96A36BE
    return bytes(rom)


def deflated(data: bytes) -> bytes:
    """The data deflated, without a header."""
    z = zlib.compressobj(9, zlib.DEFLATED, -15)
    return z.compress(data) + z.flush()


def set_encrypted_flag(zip_bytes: bytes) -> bytes:
    """Returns a copy of a one-file zip with the "encrypted" flag set in its local and central headers."""
    raw = bytearray(zip_bytes)
    for signature, flag_offset in ((b"PK\x03\x04", 6), (b"PK\x01\x02", 8)):
        raw[raw.find(signature) + flag_offset] |= 1
    return bytes(raw)


def old_name(data: bytes, name: str) -> bytes:
    """Returns a zip of one stored entry with its name in codepage 437 and no UTF-8 mark."""
    new, old = name.encode(), name.encode("cp437")
    b = bytearray(data)
    central = data.index(b"PK\x01\x02")
    end = data.index(b"PK\x05\x06")
    shorter = len(new) - len(old)
    b[end + 12 : end + 16] = (end - central - shorter).to_bytes(4, "little")
    b[end + 16 : end + 20] = (central - shorter).to_bytes(4, "little")
    for at, flags, length, where in ((central, 8, 28, 46), (0, 6, 26, 30)):
        b[at + flags + 1] &= ~8
        b[at + length : at + length + 2] = len(old).to_bytes(2, "little")
        b[at + where : at + where + len(new)] = old
    return bytes(b)


def main() -> None:
    """Writes the files into the folder given on the command line."""
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    rnd = random.Random(SEED)
    data = image_data(rnd)
    other = data[::-1]
    (out / "image.bin").write_bytes(data)
    (out / "other.bin").write_bytes(other)
    basic = basic48(rnd)
    plus2 = basic.replace(b"Start tape, then press", b"Press REC & PLAY, then")
    plus2 = plus2.replace(b"Sinclair Research Lt\xe4", b"Amstrad             \xa0")
    for name, rom in (("basic48", basic), ("plus2", plus2)):
        (out / f"{name}.rom").write_bytes(rom)
        (out / f"{name}.deflate").write_bytes(deflated(rom))

    with zipfile.ZipFile(out / "stored.zip", "w", zipfile.ZIP_STORED) as z:
        z.writestr("image.bin", data)
    with zipfile.ZipFile(out / "deflated.zip", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("notes.txt", "not an image")
        z.writestr("1.0/MSPX.0.30.alpha.bin", data)
        z.writestr("MSPX.0.31.alpha.bin", other)
        z.comment = b"a comment at the end"
    with zipfile.ZipFile(out / "comment.zip", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("a/MSPX.0.40.alpha.bin", other)
        z.comment = bytes(rnd.randrange(32, 127) for _ in range(3000))  # end record before the last 1 KB
    with zipfile.ZipFile(out / "names.zip", "w", zipfile.ZIP_STORED) as z:
        for name in ("1.4: a", "1.4? a", "1.4\x7f", "1.4|" + "x" * 80, "..", "1.4.7 good"):
            z.writestr(f"a/{name}.bin", b"x")
    # what macOS adds for each file, and hidden ones
    with zipfile.ZipFile(out / "macos.zip", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("__MACOSX/._MSPX.0.50.alpha.bin", b"x")
        z.writestr("a/__MACOSX/MSPX.0.51.alpha.bin", b"x")
        z.writestr("a/.MSPX.0.52.alpha.bin", b"x")
        z.writestr("a.b/MSPX.0.53.alpha.bin", data)
    # an image that says it is bigger than any flash
    with zipfile.ZipFile(out / "huge.zip", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("MSPX.0.60.alpha.bin", bytes(16 * 1024 * 1024 + 1))
    # a directory of 500 KB, longer than the memory of a board without PSRAM
    with zipfile.ZipFile(out / "big.zip", "w", zipfile.ZIP_STORED) as z:
        for i in range(500):
            info = zipfile.ZipInfo(f"{i:03}.bin" if i != 7 else "n" * 3000)
            info.extra = b"\x99\x99\xf0\x01" + bytes([i & 255]) * 496
            info.comment = b"c" * 500
            z.writestr(info, f"image {i}")
        z.comment = b"z" * 60000
    # a name in codepage 437, as old zip programs write it, and the same one in UTF-8
    info = zipfile.ZipInfo("Año/Nº1 ESPectrum.1.4.bin")
    with zipfile.ZipFile(out / "utf8.zip", "w", zipfile.ZIP_STORED) as z:
        z.writestr(info, data)
    (out / "cp437.zip").write_bytes(old_name((out / "utf8.zip").read_bytes(), info.filename))
    (out / "encrypted.zip").write_bytes(set_encrypted_flag((out / "stored.zip").read_bytes()))
    (out / "broken.zip").write_bytes(b"this is not a zip file" * 10)


if __name__ == "__main__":
    main()
