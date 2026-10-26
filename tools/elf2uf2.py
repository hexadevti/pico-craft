"""Convert the RP2350 firmware ELF to UF2 (stand-in for `picotool uf2 convert`).

The picotool the Pico SDK builds with the local WinLibs gcc crashes, so the
build runs this instead. Writes every loadable segment that lands in flash
(by physical/load address) as 256-byte UF2 blocks for family rp2350-arm-s.

Usage: python elf2uf2.py input.elf output.uf2
"""
import struct
import sys

UF2_MAGIC0 = 0x0A324655
UF2_MAGIC1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30
UF2_FLAG_FAMILY_ID = 0x00002000
FAMILY_RP2350_ARM_S = 0xE48BFF59
FLASH_START = 0x10000000
FLASH_END = 0x12000000
PAGE = 256


def load_segments(data):
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        sys.exit("not a 32-bit little-endian ELF")
    e_phoff, = struct.unpack_from("<I", data, 28)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 42)
    image = {}
    for i in range(e_phnum):
        p_type, p_offset, _vaddr, p_paddr, p_filesz = struct.unpack_from(
            "<IIIII", data, e_phoff + i * e_phentsize)
        if p_type != 1 or p_filesz == 0:      # PT_LOAD with file contents
            continue
        if not (FLASH_START <= p_paddr and p_paddr + p_filesz <= FLASH_END):
            sys.exit("segment at 0x%08x is outside flash" % p_paddr)
        for j in range(p_filesz):
            image[p_paddr + j] = data[p_offset + j]
    return image


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        image = load_segments(f.read())
    if not image:
        sys.exit("no flash segments")
    pages = sorted({a & ~(PAGE - 1) for a in image})
    out = bytearray()
    for n, base in enumerate(pages):
        payload = bytes(image.get(base + i, 0) for i in range(PAGE))
        out += struct.pack("<IIIIIIII", UF2_MAGIC0, UF2_MAGIC1,
                           UF2_FLAG_FAMILY_ID, base, PAGE, n, len(pages),
                           FAMILY_RP2350_ARM_S)
        out += payload.ljust(476, b"\0")
        out += struct.pack("<I", UF2_MAGIC_END)
    with open(sys.argv[2], "wb") as f:
        f.write(out)
    print("%s: %d blocks, %d bytes of flash" %
          (sys.argv[2], len(pages), len(pages) * PAGE))


if __name__ == "__main__":
    main()
