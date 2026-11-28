#!/usr/bin/env python3
"""Extract the Qualcomm UEFI DXE drivers from an MSM8996 XBL image into a
Mu-Silicium style Binaries/<device> tree (binary INFs).

    extract-xbl.py <xbl.bin> <Mu-Silicium/Binaries/h1>

The XBL of MSM8996 phones carries Qualcomm's own AArch64 UEFI (ClockDxe,
UFSDxe, PmicDxe, ...). Those are proprietary: the tree this script writes
must not be redistributed, it is rebuilt from the user's own phone dump.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fvdump  # noqa: E402  (parses FVs at import of main(); we drive it)

# UI name in XBL -> INF base name used in h1Pkg (identical unless noted)
WANTED = [
    'EnvDxe', 'SmemDxe', 'DALSys', 'HWIODxeDriver', 'ChipInfo', 'PlatformInfoDxeDriver',
    'GlinkDxe', 'ULogDxe', 'NpaDxe', 'ClockDxeDriver', 'SdccDxe', 'UFSDxe', 'DALTLMM',
    'I2C', 'SPMI', 'PmicDxe', 'AdcDxe', 'TsensDxe', 'ButtonsDxe', 'UsbfnDwc3Dxe',
    'UsbMsdDxe', 'UsbDeviceDxe', 'UsbConfigDxe', 'TzDxe', 'HashDxe', 'RngDxe',
    'DisplayDxe', 'PcieDxe',
]
RAW = {'SecParti.cfg': 'SecParti.cfg', 'PmicChargerApp.cfg': 'QcomChargerCfg.cfg', 'uefiplat.cfg': 'uefiplat.cfg'}

INF = """[Defines]
  INF_VERSION                    = 0x0001001B
  BASE_NAME                      = {name}
  FILE_GUID                      = {guid}
  MODULE_TYPE                    = {mtype}
  VERSION_STRING                 = 1.0
  ENTRY_POINT                    = EfiEntry

[Binaries.AARCH64]
{depex}  PE32|{name}.efi|*

[Depex]
  TRUE
"""


def subsystem(pe):
    o = struct.unpack_from('<I', pe, 0x3c)[0]
    return struct.unpack_from('<H', pe, o + 24 + 68)[0]


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1], sys.argv[2]
    fvdump.found.clear()
    data = open(src, 'rb').read()
    i = 0
    import io, contextlib
    with contextlib.redirect_stdout(io.StringIO()):
        while (i := data.find(b'_FVH', i + 1)) > 0:
            fvdump.fv(data[i - 40:], 0)
    byname = {f.get('name'): f for f in fvdump.found if f.get('name')}

    missing = [n for n in WANTED if n not in byname]
    for n in WANTED:
        f = byname.get(n)
        if not f or 'pe' not in f:
            continue
        if f.get('mach') != 'AARCH64':
            sys.exit(f'{n}: not an AArch64 image ({f.get("mach")})')
        d = os.path.join(dst, 'QcomPkg', 'Drivers', n)
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, n + '.efi'), 'wb').write(f['pe'])
        depex = ''
        if 'depex' in f:
            open(os.path.join(d, n + '.depex'), 'wb').write(f['depex'])
            depex = f'  DXE_DEPEX|{n}.depex|*\n'
        # Silicium only has a binary rule for DXE_DRIVER; the FFS type (DRIVER)
        # is the same for runtime drivers and the PE subsystem is kept.
        mtype = 'DXE_DRIVER'
        open(os.path.join(d, n + '.inf'), 'w').write(
            INF.format(name=n, guid=str(f['guid']).upper(), mtype=mtype, depex=depex))
        print(f'{n:24} {mtype:20} {f["guid"]}')

    rd = os.path.join(dst, 'RawFiles')
    os.makedirs(rd, exist_ok=True)
    for ui, out in RAW.items():
        f = byname.get(ui)
        if f and 'raw' in f:
            open(os.path.join(rd, out), 'wb').write(f['raw'])
            print(f'{out:24} RAW')
        else:
            missing.append(ui)
    if missing:
        print('missing:', ', '.join(missing))


if __name__ == '__main__':
    main()
