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


# --- minimal AML walker for the direct children of the top-level \_SB scope

def namestring(data, i):
    """Return (name, length) of the AML NameString at i."""
    j = i
    prefix = ''
    while data[j] in (0x5C, 0x5E):                 # '\\' root, '^' parent
        prefix += chr(data[j]); j += 1
    if data[j] == 0x00:                            # NullName
        return prefix, j + 1 - i
    if data[j] == 0x2E:                            # DualNamePrefix
        segs = [data[j + 1:j + 5], data[j + 5:j + 9]]; j += 9
    elif data[j] == 0x2F:                          # MultiNamePrefix
        n = data[j + 1]; segs = [data[j + 2 + 4 * k:j + 6 + 4 * k] for k in range(n)]; j += 2 + 4 * n
    else:
        segs = [data[j:j + 4]]; j += 4
    return prefix + '.'.join(x.decode('ascii').rstrip('_') or '_' for x in segs), j - i


def skip_dataobj(data, i):
    op = data[i]
    if op in (0x00, 0x01, 0xFF):
        return i + 1
    if op == 0x0A: return i + 2
    if op == 0x0B: return i + 3
    if op == 0x0C: return i + 5
    if op == 0x0E: return i + 9
    if op == 0x0D: return data.index(0, i + 1) + 1
    if op in (0x11, 0x12, 0x13):
        v, n = pkglen(data, i + 1); return i + 1 + v
    if op == 0x5B and data[i + 1] == 0x30:        # Revision
        return i + 2
    if chr(op).isupper() or op in (0x5C, 0x5E, 0x5F, 0x2E, 0x2F):
        return i + namestring(data, i)[1]
    raise SystemExit(f'unsupported data object 0x{op:02x} at 0x{i:x}')


def children(data, start, end):
    """Yield (kind, name, offset, end) for each term in [start, end)."""
    i = start
    while i < end:
        op = data[i]
        if op == 0x5B:
            ext = data[i + 1]
            if ext in (0x82, 0x84, 0x85, 0x83, 0x81, 0x86, 0x87):  # Device, PowerRes, ThermalZone, Processor, Field, IndexField, BankField
                v, n = pkglen(data, i + 2)
                name = namestring(data, i + 2 + n)[0] if ext != 0x81 else ''
                kind = {0x82: 'Device', 0x84: 'PowerResource', 0x85: 'ThermalZone', 0x83: 'Processor'}.get(ext, 'Field')
                yield kind, name, i, i + 2 + v; i = i + 2 + v
            elif ext == 0x80:                     # OperationRegion NameString space offset length
                name, ln = namestring(data, i + 2); j = i + 2 + ln + 1
                j = skip_dataobj(data, j); j = skip_dataobj(data, j)
                yield 'OperationRegion', name, i, j; i = j
            elif ext in (0x01,):                  # Mutex NameString SyncFlags
                name, ln = namestring(data, i + 2); yield 'Mutex', name, i, i + 2 + ln + 1; i = i + 2 + ln + 1
            elif ext == 0x02:                     # Event
                name, ln = namestring(data, i + 2); yield 'Event', name, i, i + 2 + ln; i = i + 2 + ln
            else:
                raise SystemExit(f'unsupported opcode 5B {ext:02x} at 0x{i:x}')
        elif op in (0x10, 0x14):                   # Scope, Method
            v, n = pkglen(data, i + 1)
            name = namestring(data, i + 1 + n)[0]
            yield ('Scope' if op == 0x10 else 'Method'), name, i, i + 1 + v; i = i + 1 + v
        elif op == 0x08:                           # Name NameString DataObject
            name, ln = namestring(data, i + 1); j = skip_dataobj(data, i + 1 + ln)
            yield 'Name', name, i, j; i = j
        elif op == 0x15:                           # External NameString type argcount
            name, ln = namestring(data, i + 1); yield 'External', name, i, i + 1 + ln + 2; i = i + 1 + ln + 2
        else:
            raise SystemExit(f'unsupported opcode 0x{op:02x} at 0x{i:x}')


def keep_only(data, keep):
    """Drop every Device directly under the top-level \\_SB scope (and the
    Scope (\\_SB.X) extensions of dropped devices) that is not in keep."""
    assert data[36] == 0x10
    v, n = pkglen(data, 37)
    body = 37 + n + namestring(data, 37 + n)[1]
    end = 37 + v
    kept, dropped = bytearray(), []
    for kind, name, s, e in children(data, body, end):
        short = name.split('.')[-1]
        target = name[len('\\SB.'):].split('.')[0] if name.startswith('\\SB.') else short
        drop = (kind == 'Device' and short not in keep) or \
               (kind == 'Scope' and target not in keep)
        if drop:
            dropped.append(name)
        else:
            kept += data[s:e]
    new_v = v - ((end - body) - len(kept))
    out = bytearray(data[:37]) + encode_pkglen(new_v, n) + data[37 + n:body] + kept + data[end:]
    return out, dropped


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
    keep = os.environ.get('BSP_DSDT_KEEP')
    if keep:
        data, dropped = keep_only(bytes(data), set(keep.split(',')) | {'USB0'})
        struct.pack_into('<I', data, 4, len(data))
        data[9] = 0
        data[9] = (-sum(data)) & 0xFF
        print(f'kept {keep} (+USB0), dropped {len(dropped)} top-level objects')
    open(dst, 'wb').write(data)
    print(f'{dst}: URS0 ({e - s} bytes) replaced by USB0 xHCI ({len(new)} bytes), {len(data)} bytes')


if __name__ == '__main__':
    main()
