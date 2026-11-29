#!/usr/bin/env python3
"""Generate the static ACPI tables (MADT, GTDT, FADT) for Qualcomm MSM8996.

    gen-acpi.py <out-dir>

All values come from the stock MSM8996 (LG H850/H860) device tree:
  GIC-500   GICD 0x09BC0000, GICR 0x09C00000 (0x40000 per CPU: VLPI frames, GICR_TYPER.VLPIS)
  CPUs      MPIDR 0x000, 0x001 (Kryo silver), 0x100, 0x101 (Kryo gold)
  PSCI 1.0  via SMC
  timer     PPI 13/14/11/10 -> GSIV 29 (S EL1), 30 (NS EL1), 27 (virt), 26 (NS EL2)
  PMU       PPI 7 -> GSIV 23,   VGIC maintenance PPI 9 -> GSIV 25
"""
import os
import struct
import sys

OEM_ID = b'QCOM  '
OEM_TABLE_ID = b'MSM8996 '
OEM_REV = 0x8996
CREATOR_ID = b'LGH1'
CREATOR_REV = 1


def table(sig, rev, body):
    length = 36 + len(body)
    hdr = struct.pack('<4sIBB6s8sI4sI', sig, length, rev, 0, OEM_ID, OEM_TABLE_ID,
                      OEM_REV, CREATOR_ID, CREATOR_REV)
    t = bytearray(hdr + body)
    t[9] = (-sum(t)) & 0xFF
    return bytes(t)


def madt():
    body = struct.pack('<II', 0, 0)               # local APIC address, flags
    # CPU 0x101 is kept out of the OS: it runs the display kicker for the
    # command-mode panel (IstariPkg H1DisplayRefreshDxe).
    cpus = [(0, 0x000, 0), (1, 0x001, 0), (2, 0x100, 1)]
    for uid, mpidr, eff in cpus:
        body += struct.pack('<BBHIIIIIQQQQIQQBBH',
                            0x0B, 80, 0,          # GICC, length (ACPI 6.3)
                            uid, uid,             # CPU interface number, ACPI UID
                            1,                    # enabled
                            0,                    # parking protocol version (PSCI is used)
                            23,                   # PMU GSIV
                            0,                    # parked address
                            0,                    # GICC base (GICv3 sysregs)
                            0, 0,                 # GICV, GICH
                            25,                   # VGIC maintenance GSIV
                            0x09C00000 + uid * 0x40000,  # GICR frame
                            mpidr, eff, 0, 0)
    body += struct.pack('<BBHIQIB3s', 0x0C, 24, 0, 0, 0x09BC0000, 0, 3, b'\0' * 3)  # GICD v3
    return table(b'APIC', 5, body)


def gtdt():
    body = struct.pack('<QI', 0xFFFFFFFFFFFFFFFF, 0)
    for gsiv in (29, 30, 27, 26):                 # S-EL1, NS-EL1, virtual, NS-EL2
        body += struct.pack('<II', gsiv, 0)       # level, active high (PPIs)
    body += struct.pack('<QII', 0xFFFFFFFFFFFFFFFF, 0, 0)   # no platform timers
    return table(b'GTDT', 2, body)


def fadt():
    gas0 = b'\0' * 12
    body = bytearray(276 - 36)
    o = lambda off: off - 36                      # field offsets from ACPI spec
    body[o(45)] = 8                               # PM profile: tablet
    struct.pack_into('<I', body, o(112), (1 << 20) | (1 << 21))   # HW_REDUCED_ACPI | LOW_POWER_S0_IDLE
    struct.pack_into('<H', body, o(129), 0x0001)  # ARM boot flags: PSCI compliant (SMC)
    body[o(131)] = 3                              # FADT minor revision (6.3)
    struct.pack_into('<Q', body, o(268), 0)       # hypervisor vendor id
    return table(b'FACP', 6, bytes(body))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else '.'
    os.makedirs(out, exist_ok=True)
    for name, data in (('APIC', madt()), ('GTDT', gtdt()), ('FACP', fadt())):
        open(os.path.join(out, name + '.aml'), 'wb').write(data)
        print(f'{name}.aml {len(data)} bytes')


if __name__ == '__main__':
    main()
