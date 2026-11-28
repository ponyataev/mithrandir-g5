/** @file
 *
 *  Memory map for the LG G5 (h1: H850 / H860 / ..., MSM8996, 4 GB DDR).
 *
 *  Sources:
 *   - Qualcomm uefiplat.cfg extracted from the device's own XBL
 *     (tools/fvdump.py) for the SoC carve-outs and the register windows;
 *   - stock LG device tree (reserved-memory) for LG's own carve-outs:
 *       removed_regions  0x85800000 + 0x02800000
 *       modem_region     0x88800000 + 0x06100000
 *       peripheral       0x8E900000 + 0x02D00000   (-> 0x91600000)
 *       cont_splash_mem  0x83401000 + 0x023FF000
 *       splash_hdmi      0xB1C00000 + 0x023FF000
 *       ramoops          0xC0000000 + 0x00100000
 *       crash_fb         0xC0100000 + 0x00C00000
 *   - aboot loads the boot image at 0x80008000 (kernel) / 0x82200000
 *     (ramdisk) / 0x80000100 (tags): kept reserved as "Kernel".
 *
 *  ASSUMPTION: 4 GB of contiguous DDR at 0x80000000 - 0x17FFFFFFF (all G5
 *  variants ship with 4 GB). The upper bank is described statically instead
 *  of being read from SMEM RAM partitions.
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include <Library/MemoryMapLib.h>

STATIC
EFI_MEMORY_REGION_DESCRIPTOR
gMemoryDescriptor[] = {
  // Name, Address, Length, HobOption, ResourceType, ResourceAttribute, MemoryType, ArmAttribute

  // DDR Regions
  // MSM8996 LK loads 64-bit "kernels" at 0x80080000 whatever the header says
  // (ABOOT_FORCE_KERNEL64_ADDR). Combo image (tools/make-combo.py): TWRP Image
  // at 0x80080000, shim at 0x81A80000, this FD in place at 0x81A81000.
  {"Kernel",             0x80000000, 0x01A81000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"UEFI FD",            0x81A81000, 0x00400000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK},
  {"Kernel Ramdisk",     0x81E81000, 0x01580000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"Display Reserved",   0x83401000, 0x023FF000, AddMem, MEM_RES, SYS_MEM_CAP, Reserv, WRITE_THROUGH_XN},
  {"HYP EFS Removed",    0x85800000, 0x00800000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, NS_DEVICE},
  {"SMEM",               0x86000000, 0x00200000, AddMem, MEM_RES, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"TZ Stargate",        0x86200000, 0x02600000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, NS_DEVICE},
  {"PIL Region",         0x88800000, 0x08E00000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, NS_DEVICE},
  // aboot (LK) image at 0x91D00000, plus its heap/stack
  {"ABOOT Reserved",     0x91600000, 0x00E00000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"SEC Heap",           0x92400000, 0x0008C000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"MMU PageTables",     0x9248D000, 0x00003000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"UEFI Stack",         0x92490000, 0x00040000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"DBI Dump",           0x924D0000, 0x00027000, AddMem, SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},
  {"Log Buffer",         0x924F7000, 0x00008000, AddMem, SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},
  {"Info Blk",           0x924FF000, 0x00001000, AddMem, SYS_MEM, SYS_MEM_CAP, RtData, WRITE_BACK_XN},
  {"FV Region",          0x92500000, 0x00200000, AddMem, SYS_MEM, SYS_MEM_CAP, BsData, WRITE_BACK_XN},
  {"DXE Heap",           0x92700000, 0x0D900000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},
  {"RAM Partition",      0xA0000000, 0x11C00000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},
  {"Splash HDMI",        0xB1C00000, 0x02400000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"RAM Partition",      0xB4000000, 0x0C000000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},
  // Uncached: UEFI writes its log here (IstariPkg RamoopsLog.h), it has to be in DRAM at reset
  {"Ramoops",            0xC0000000, 0x00100000, AddMem, SYS_MEM, UNCACHEABLE, Reserv, UNCACHED_UNBUFFERED_XN},
  {"LG Crash FB",        0xC0100000, 0x00C00000, AddMem, SYS_MEM, SYS_MEM_CAP, Reserv, WRITE_BACK_XN},
  {"RAM Partition",      0xC0D00000, 0x3F300000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},
  // DDR ends at 0x17E4BFFFF for HLOS (LG kernel /proc/iomem: "c0100000-17e4bffff
  // : System RAM"): the top 0x1B40000 is a secure carve-out. Describing it as
  // RAM made Windows reset the board ~0.2 s after ExitBootServices.
  {"RAM Partition",     0x100000000, 0x7E4C0000, AddMem, SYS_MEM, SYS_MEM_CAP, Conv,   WRITE_BACK_XN},

  // Other Memory Regions
  {"IMEM Base",          0x06680000, 0x00040000, NoHob,  MMAP_IO, INITIALIZED, Conv,   NS_DEVICE},
  {"IMEM Cookie Base",   0x066BF000, 0x00001000, AddDev, MMAP_IO, INITIALIZED, Conv,   NS_DEVICE},

  // Register Regions (uefiplat.cfg)
  {"RPM MSG RAM",        0x00068000, 0x00008000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"Security Ctrl",      0x00070000, 0x00010000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"PRNG_CFG_PRNG",      0x00080000, 0x00010000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"GCC CLK CTL",        0x00300000, 0x000A0000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"MPM2 MPM",           0x004A0000, 0x00040000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"PCIE WRAPPER AHB",   0x00600000, 0x00018000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"UFS UFS REGS",       0x00620000, 0x00020000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"CRYPTO0 CRYPTO",     0x00640000, 0x00040000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"CORE_TOP_CSR",       0x00700000, 0x00100000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"MMSS",               0x00800000, 0x00800000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"TLMM CSR",           0x01000000, 0x00310000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"PCIE PHY",           0x00034000, 0x00004000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"PMIC ARB SPMI",      0x04000000, 0x01C00000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"HMSS_QLL",           0x06400000, 0x00200000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"USB30_PRIM",         0x06A00000, 0x00200000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"COPSS_ISTARI",       0x07400000, 0x00400000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"HMSS",               0x09800000, 0x00030000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"APSS_WDT",           0x09830000, 0x00001000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"HMSS 2",             0x09831000, 0x003CF000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"APSS_GIC500_GICR",   0x09C00000, 0x00100000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"HMSS 3",             0x09D00000, 0x00300000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE},
  {"PCIE WRAPPER AXI",   0x0C000000, 0x04000000, AddDev, MMAP_IO, UNCACHEABLE, MmIO,   NS_DEVICE}
};

VOID
GetMemoryMap (
  OUT EFI_MEMORY_REGION_DESCRIPTOR **MemoryDescriptor,
  OUT UINT8                         *MemoryDescriptorCount)
{
  *MemoryDescriptor      = gMemoryDescriptor;
  *MemoryDescriptorCount = ARRAY_SIZE (gMemoryDescriptor);
}
