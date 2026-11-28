#!/usr/bin/env python3
"""Build a combo boot.img: TWRP kernel + ramdisk + stock DTBs, with the UEFI FD
and a small shim appended to the kernel (see comboshim.S).

    make-combo.py <twrp-boot.img> <SILICIUM_UEFI.fd> <out.img>

The UEFI FD must be built for FD_BASE = KERNEL_LOAD + FD_OFFSET.
"""
import gzip
import os
import struct
import subprocess
import sys
import tempfile
import zlib

KERNEL_LOAD = 0x80080000      # MSM8996 LK: ABOOT_FORCE_KERNEL64_ADDR
SHIM_OFFSET = 0x1A00000
FD_OFFSET = SHIM_OFFSET + 0x1000
FD_SIZE = 0x400000
FLAG_ADDR = 0xC00FF000
FLAG_MAGIC = 0x214E555249464555   # "UEFIRUN!"
HERE = os.path.dirname(os.path.abspath(__file__))


def build_shim(tmp):
    obj, elf, binf = (os.path.join(tmp, n) for n in ('s.o', 's.elf', 's.bin'))
    subprocess.check_call(['clang', '--target=aarch64-linux-gnu', '-c', os.path.join(HERE, 'comboshim.S'), '-o', obj,
                           f'-DFLAG_ADDR={FLAG_ADDR:#x}', f'-DFLAG_MAGIC={FLAG_MAGIC:#x}', f'-DSHIM_OFFSET={SHIM_OFFSET:#x}'])
    subprocess.check_call(['ld.lld', f'-Ttext={KERNEL_LOAD + SHIM_OFFSET:#x}', '-e', '_shim', obj, '-o', elf])
    subprocess.check_call(['llvm-objcopy', '-O', 'binary', elf, binf])
    shim = open(binf, 'rb').read()
    assert len(shim) <= 0x1000
    return shim


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    boot = open(sys.argv[1], 'rb').read()
    fd = open(sys.argv[2], 'rb').read()
    assert len(fd) == FD_SIZE, hex(len(fd))
    assert fd[40:44] == b'_FVH'

    magic, ks, ka, rs, ra, ss, sa, ta, ps = struct.unpack_from('<8s8I', boot, 0)
    assert magic == b'ANDROID!' and ss == 0
    rest_hdr = boot[36:ps]                      # page_size onwards: dt/os_version/name/cmdline/id
    kern = boot[ps:ps + ks]
    roff = ps + ((ks + ps - 1) // ps) * ps
    ramdisk = boot[roff:roff + rs]

    d = zlib.decompressobj(16 + 15)
    image = bytearray(d.decompress(kern))
    dtbs = d.unused_data
    assert image[0x38:0x3c] == b'ARMd'
    code1 = struct.unpack_from('<I', image, 4)[0]
    assert code1 >> 26 == 0b000101, 'code1 is not "b stext"'
    assert len(image) <= SHIM_OFFSET

    with tempfile.TemporaryDirectory() as tmp:
        shim = build_shim(tmp)

    # code0: branch to the shim (replaces the EFI "MZ" nop)
    struct.pack_into('<I', image, 0, 0x14000000 | (SHIM_OFFSET // 4))
    total = FD_OFFSET + FD_SIZE
    struct.pack_into('<Q', image, 16, max(struct.unpack_from('<Q', image, 16)[0], total))  # image_size
    blob = bytes(image) + bytes(SHIM_OFFSET - len(image)) + shim + bytes(0x1000 - len(shim)) + fd
    assert len(blob) == total

    kgz = gzip.compress(blob, 9, mtime=0) + dtbs
    hdr = struct.pack('<8s7I', magic, len(kgz), ka, rs, ra, 0, sa, ta) + rest_hdr
    page = lambda b: b + bytes((-len(b)) % ps)
    out = page(hdr) + page(kgz) + page(ramdisk)
    open(sys.argv[3], 'wb').write(out)
    print(f'{sys.argv[3]}: {len(out)} bytes, kernel {len(kgz)} (Image {len(image):#x} + shim + FD @ {KERNEL_LOAD + FD_OFFSET:#x}), ramdisk {rs}, dtbs {len(dtbs)}')


if __name__ == '__main__':
    main()
