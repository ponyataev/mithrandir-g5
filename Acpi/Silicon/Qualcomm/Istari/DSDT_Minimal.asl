//
// Minimal DSDT for Qualcomm MSM8996: processors only.
//
// Enough for the Windows boot manager / winload and for an ACPI Linux
// kernel to bring up the CPUs, GIC and timers. Peripheral devices (UFS, USB,
// PMIC, GPU, ...) need the Qualcomm Windows drivers that match their _HIDs;
// for MSM8996 those exist only as ARM32 binaries for Windows 10 Mobile
// (HP Elite x3), so they are not described here yet.
//
// SPDX-License-Identifier: BSD-2-Clause-Patent
//

DefinitionBlock ("DSDT_Minimal.aml", "DSDT", 2, "QCOM  ", "MSM8996 ", 3)
{
    Scope (\_SB)
    {
        Device (CPU0)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 0)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU1)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 1)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        Device (CPU2)
        {
            Name (_HID, "ACPI0007")
            Name (_UID, 2)
            Method (_STA, 0, NotSerialized) { Return (0x0F) }
        }

        //
        // Primary USB (DWC3 2.70a) left in xHCI host mode, USB 2.0 only, by
        // IstariPkg UsbHostDxe: Windows binds its inbox usbxhci driver.
        // SPI 131 -> GSIV 163 (same as the Elite x3 / Qualcomm M8996 DSDT).
        //
        Device (USB0)
        {
            Name (_HID, "PNP0D10")
            Name (_UID, 0)
            Name (_CCA, Zero)
            Name (_CRS, ResourceTemplate ()
            {
                Memory32Fixed (ReadWrite, 0x06A00000, 0x00100000)
                Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 163 }
            })
            Method (_STA, 0, NotSerialized) { Return (0x0F) }

            Device (RHUB)
            {
                Name (_ADR, Zero)
                Device (HS01)
                {
                    Name (_ADR, One)
                    Name (_UPC, Package (0x04) { One, 0x09, Zero, Zero })   // connectable, Type-C
                }
                Device (SS01)
                {
                    Name (_ADR, 0x02)
                    Name (_UPC, Package (0x04) { Zero, 0xFF, Zero, Zero })  // no SuperSpeed PHY yet
                }
            }
        }
    }
}
