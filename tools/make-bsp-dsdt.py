#!/usr/bin/env python3
"""Build the DSDT the Snapdragon 820 BSP drivers expect, from the Qualcomm
M8996 DSDT inside the user's own HP Elite x3 image (nothing of it is kept in
this repository).

    make-bsp-dsdt.py <elitex3 PLAT/ACPI/dsdt.aml> <out.aml>

The original AML is patched in binary form (a disassemble/reassemble round
trip of this table is not reliable):
  * Device (URS0) - the USB role switch, which needs Qualcomm's URS stack - is
    replaced by a plain xHCI device USB0 (PNP0D10, Windows inbox usbxhci) for
    the controller IstariPkg UsbHostDxe leaves in host mode;
  * the PkgLength of every enclosing top-level Scope and the table length and
    checksum are updated (PkgLength keeps its encoded byte count).
"""
import os
import struct
import subprocess
import sys
import tempfile

USB0_ASL = r'''
DefinitionBlock ("", "SSDT", 2, "LGG5  ", "USB0    ", 1)
{
    Scope (\_SB)
    {
        Device (USB0)
        {
            Name (_HID, "PNP0D10")
            Name (_UID, Zero)
            Name (_CCA, Zero)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x06A00000, 0x00100000)
                Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 163 }
            })
            Device (RHUB)
            {
                Name (_ADR, Zero)
                Device (HS01)
                {
                    Name (_ADR, One)
                    Name (_UPC, Package (0x04) { One, 0x09, Zero, Zero })
                }
            }
        }
    }
}
'''


def pkglen(data, i):
    """Decode an AML PkgLength at i: (value, encoded byte count)."""
    b0 = data[i]
    n = b0 >> 6
    if n == 0:
        return b0 & 0x3F, 1
    v = b0 & 0x0F
    for k in range(n):
        v |= data[i + 1 + k] << (4 + 8 * k)
    return v, n + 1


def encode_pkglen(value, nbytes):
    if nbytes == 1:
        assert value < 0x40
        return bytes([value])
    assert value < (1 << (4 + 8 * (nbytes - 1)))
    out = [((nbytes - 1) << 6) | (value & 0x0F)]
    value >>= 4
    for _ in range(nbytes - 1):
        out.append(value & 0xFF)
        value >>= 8
    return bytes(out)


def find_device(data, name, start=36):
    i = start
    while True:
        i = data.find(b'\x5b\x82', i)
        if i < 0:
            return None
        v, n = pkglen(data, i + 2)
        if data[i + 2 + n:i + 2 + n + 4] == name:
            return i, i + 2 + v          # DeviceOp start, end (PkgLength counts from itself)
        i += 2


def compile_usb0():
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, 'usb0.asl')
        open(src, 'w').write(USB0_ASL)
        subprocess.check_call(['iasl', '-p', os.path.join(tmp, 'usb0'), src],
                              stdout=subprocess.DEVNULL)
        aml = open(os.path.join(tmp, 'usb0.aml'), 'rb').read()
    s, e = find_device(aml, b'USB0')
    return aml[s:e]


def top_level_scopes(data):
    """Walk the DSDT body: top-level terms of this table are Scope ops only
    (plus a few Name/External ops) - return (offset, pkglen offset, value, nbytes)."""
    scopes = []
    i = 36
    while i < len(data):
        op = data[i]
        if op == 0x10:                       # ScopeOp
            v, n = pkglen(data, i + 1)
            scopes.append((i, i + 1, v, n))
            i = i + 1 + v
        elif op in (0x5B,) and data[i + 1] in (0x82, 0x80, 0x81, 0x84, 0x85, 0x01):
            v, n = pkglen(data, i + 2) if data[i + 1] != 0x80 else (0, 0)
            if data[i + 1] == 0x80:
                raise SystemExit(f'unsupported top-level OperationRegion at 0x{i:x}')
            i = i + 2 + v
        else:
            raise SystemExit(f'unsupported top-level opcode 0x{op:02x} at 0x{i:x}')
    return scopes


def main():
    src, dst = sys.argv[1], sys.argv[2]
    data = bytearray(open(src, 'rb').read())
    assert data[:4] == b'DSDT'
    assert len(data) == struct.unpack_from('<I', data, 4)[0]

    found = find_device(data, b'URS0')
    if not found:
        sys.exit('Device (URS0) not found')
    s, e = found
    new = compile_usb0()
    delta = len(new) - (e - s)

    for off, plo, v, n in top_level_scopes(bytes(data)):
        if off < s and e <= plo + v:
            data[plo:plo + n] = encode_pkglen(v + delta, n)
            print(f'Scope at 0x{off:x}: PkgLength {v} -> {v + delta} ({n} bytes)')

    data[s:e] = new
    struct.pack_into('<I', data, 4, len(data))
    data[10:16] = b'QCOMM '
    data[16:24] = b'LGG5BSP '
    data[9] = 0
    data[9] = (-sum(data)) & 0xFF
    open(dst, 'wb').write(data)
    print(f'{dst}: URS0 ({e - s} bytes) replaced by USB0 xHCI ({len(new)} bytes), {len(data)} bytes')


if __name__ == '__main__':
    main()
