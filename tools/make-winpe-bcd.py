#!/usr/bin/env python3
"""Build a WinPE media BCD (ramdisk boot of \\sources\\boot.wim) on Linux.

    LD_LIBRARY_PATH=<dir with libhivex.so.0> make-winpe-bcd.py <bcdlib dir> <template BCD> <out BCD>

<template BCD> is the ARM64 BCD template from the Windows ADK WinPE boot files;
<bcdlib dir> contains bcdlib.py (github.com/J0SH1X/bcdtools, libhivex wrapper).

Device element encoding (no public spec): reconstructed from a real WinRE
ramdisk element (github.com/kupiakos/pybcd test/BCDrecovery) and ReactOS
boot/environ (BL_DEVICE_DESCRIPTOR, 0x48 bytes, BootDevice = 5):

  ramdisk=[boot]<path>,{options}:
    GUID options
    u32 DeviceType=0 (Disk)  u32 Flags=1  u32 Size  u32 0
    u32 LocalType=3 (RamDisk)  u32 0  u64 ImageBase=0  u64 ImageSize=0
    u32 Version=1  u32 Length (=12 + parent + path)  u32 PathType=5
    parent device (boot: u32 5, u32 0, u32 0x48, u32 0, 56 x 0)
    path, UTF-16LE, NUL terminated
"""
import os
import shutil
import struct
import sys
import uuid

sys.path.insert(0, sys.argv[1])
import bcdlib  # noqa: E402

REG_SZ, REG_BINARY, REG_DWORD, REG_MULTI_SZ = 1, 3, 4, 7
BOOTMGR = '{9dea862c-5cdd-4e70-acc1-f32b344d4795}'
BOOTLOADERSETTINGS = '{6efb52bf-1766-41db-a6b3-0ee5eff72bd7}'
RAMDISKOPTIONS = '{7619dcc8-fafe-11d9-b411-000476eba25f}'
LOADER = '{3a1b7c52-9d64-4e0f-b7a2-61c8f5e2d901}'   # new WinPE loader entry


def u16z(s):
    return s.encode('utf-16-le') + b'\0\0'


def multi(items):
    return b''.join(u16z(s) for s in items) + b'\0\0'


def guid_le(g):
    return uuid.UUID(g.strip('{}')).bytes_le


def boot_descriptor():
    return struct.pack('<IIII', 5, 0, 0x48, 0) + bytes(0x48 - 16)


def device_boot():
    return bytes(16) + boot_descriptor()


def device_ramdisk(path, options):
    parent = boot_descriptor()
    p = u16z(path)
    file_path = struct.pack('<III', 1, 12 + len(parent) + len(p), 5) + parent + p
    local = struct.pack('<IIQQ', 3, 0, 0, 0)
    body = local + file_path
    return guid_le(options) + struct.pack('<IIII', 0, 1, 16 + len(body), 0) + body


def main():
    _, _, template, out = sys.argv
    shutil.copyfile(template, out)
    h = bcdlib.Hive(out, write=True)
    root = h.root()
    objects = h.child(root, 'Objects')

    def obj(guid, objtype):
        n = h.ensure(objects, guid)
        d = h.ensure(n, 'Description')
        h.set(d, 'Type', REG_DWORD, struct.pack('<I', objtype))
        return h.ensure(n, 'Elements')

    def el(elements, eid, typ, data):
        e = h.ensure(elements, '%08X' % eid)
        h.set(e, 'Element', typ, data)

    # {ramdiskoptions}: where boot.sdi lives
    ro = obj(RAMDISKOPTIONS, 0x30000000)
    el(ro, 0x12000004, REG_SZ, u16z('Ramdisk Options'))
    el(ro, 0x31000003, REG_BINARY, device_boot())          # ramdisksdidevice boot
    el(ro, 0x32000004, REG_SZ, u16z('\\boot\\boot.sdi'))    # ramdisksdipath

    # WinPE OS loader
    ld = obj(LOADER, 0x10200003)
    rd = device_ramdisk('\\sources\\boot.wim', RAMDISKOPTIONS)
    el(ld, 0x11000001, REG_BINARY, rd)                      # device
    el(ld, 0x21000001, REG_BINARY, rd)                      # osdevice
    el(ld, 0x12000002, REG_SZ, u16z('\\windows\\system32\\winload.efi'))
    el(ld, 0x12000004, REG_SZ, u16z('Windows PE (LG G5)'))
    el(ld, 0x12000005, REG_SZ, u16z('en-US'))
    el(ld, 0x14000006, REG_MULTI_SZ, multi([BOOTLOADERSETTINGS]))
    el(ld, 0x22000002, REG_SZ, u16z('\\windows'))
    el(ld, 0x26000010, REG_BINARY, b'\x01')                 # detecthal
    el(ld, 0x26000022, REG_BINARY, b'\x01')                 # winpe
    if os.environ.get('WINPE_TESTSIGN'):
        el(ld, 0x16000049, REG_BINARY, b'\x01')             # testsigning
        el(ld, 0x16000048, REG_BINARY, b'\x01')             # nointegritychecks
    if os.environ.get('WINPE_NUMPROC'):
        el(ld, 0x25000061, REG_BINARY, struct.pack('<Q', int(os.environ['WINPE_NUMPROC'])))  # numproc n
    if os.environ.get('WINPE_ONECPU'):
        el(ld, 0x26000060, REG_BINARY, b'\x01')             # onecpu (boot processor only)
        el(ld, 0x25000061, REG_BINARY, struct.pack('<Q', 1)) # numproc 1

    # Boot manager: straight into WinPE
    bm = h.child(h.child(objects, BOOTMGR), 'Elements')
    el(bm, 0x11000001, REG_BINARY, device_boot())           # device boot
    el(bm, 0x23000003, REG_SZ, u16z(LOADER))                 # default
    el(bm, 0x24000001, REG_MULTI_SZ, multi([LOADER]))        # displayorder
    el(bm, 0x25000004, REG_BINARY, struct.pack('<Q', 0))     # timeout 0

    h.commit()
    h.close()
    print(f'{out}: ramdisk element {len(rd)} bytes: {rd.hex()}')


if __name__ == '__main__':
    main()
