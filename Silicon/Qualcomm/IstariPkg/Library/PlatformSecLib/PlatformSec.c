/** @file
 *
 *  MSM8996 SEC-phase platform initialisation.
 *
 *  Runs first in SiliciumPkg's Sec, before the MMU is on and before
 *  FrameBufferSerialPortLib draws anything:
 *
 *   1. disables the APSS watchdog armed by the previous stage;
 *   2. converts the display pipeline aboot left running from RGB888 to
 *      XRGB8888, so cont_splash_mem becomes a linear 32 bpp framebuffer
 *      (what GOP, FrameBufferSerialPortLib and Windows' BasicDisplay need);
 *   3. for command-mode panels (the LG G5's LG4946 is one), arms ping-pong
 *      auto-refresh so the panel keeps updating with nobody kicking
 *      CTL_START, including after ExitBootServices.
 *
 *  The DSI link, PLLs and the panel itself are not touched. Every pipe is
 *  discovered at run time from what aboot programmed, nothing is assumed
 *  about which SSPP/CTL/PP aboot chose.
 *
 *  MDP5 layout: mainline drm/msm mdp5_cfg for msm8x96 (MDP = MDSS + 0x1000).
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include <Library/IoLib.h>
#include <Library/PcdLib.h>
#include <Library/PlatformSecLib.h>
#include <Library/MemoryMapHelperLib.h>

#include <RamoopsLog.h>
#include <MdpKick.h>

#include "PlatformRegisters.h"

//
// Offsets relative to MDSS (0x900000), straight from the stock LG device tree:
//   qcom,mdss-pipe-vig-off  = <0x5000 0x7000 0x9000 0xb000>
//   qcom,mdss-pipe-rgb-off  = <0x15000 0x17000 0x19000 0x1b000>
//   qcom,mdss-pipe-dma-off  = <0x25000 0x27000>
//   qcom,mdss-ctl-off       = <0x2000 0x2200 0x2400 0x2600 0x2800>
//   qcom,mdss-pingpong-off  = <0x71000 0x71800 0x72000 0x72800>
// (An earlier version used mainline-style MDP-relative values and hit
// 0x973000 for PP2: bus hang -> reset half a second after the black screen.)
//
STATIC CONST UINT32  mPipeOffsets[] = {
  0x05000, 0x07000, 0x09000, 0x0B000,   // VIG0..3
  0x15000, 0x17000, 0x19000, 0x1B000,   // RGB0..3
  0x25000, 0x27000                      // DMA0..1
};

STATIC CONST UINT32  mPipeFlushBits[] = {
  BIT0,  BIT1,  BIT2,  BIT18,
  BIT3,  BIT4,  BIT5,  BIT19,
  BIT11, BIT12
};

STATIC CONST UINT32  mPpOffsets[] = { 0x71000, 0x71800, 0x72000, 0x72800 };

STATIC
VOID
DisableWatchDogTimer (
  VOID
  )
{
  EFI_MEMORY_REGION_DESCRIPTOR  Region;

  if (!EFI_ERROR (LocateMemoryRegionByName ("APSS_WDT", &Region))) {
    MmioWrite32 (Region.Address + APSS_WDT_ENABLE_OFFSET, 0);
  }
}

STATIC
VOID
CrudeDelay (
  IN UINTN  Loops
  )
{
  volatile UINTN  Count;

  for (Count = 0; Count < Loops; Count++) {
  }
}

STATIC
VOID
MdpConvertTo32bpp (
  VOID
  )
{
  EFI_MEMORY_REGION_DESCRIPTOR  Fb;
  UINTN                         Index, Ctl, Lm, Pp;
  UINTN                         Pipe;
  UINT32                        Addr, Format, Stride, NewStride, Offset, Layer;
  UINT32                        FlushMask  = 0;
  UINT32                        CmdCtlMask = 0;
  UINT64                        *Ptr, *End;

  if (EFI_ERROR (LocateMemoryRegionByName ("Display Reserved", &Fb))) {
    return;
  }

  for (Index = 0; Index < ARRAY_SIZE (mPipeOffsets); Index++) {
    Pipe   = MDSS_BASE + mPipeOffsets[Index];
    Addr   = MmioRead32 (Pipe + SSPP_SRC0_ADDR);
    Format = MmioRead32 (Pipe + SSPP_SRC_FORMAT);
    Stride = MmioRead32 (Pipe + SSPP_SRC_STRIDE_A) & 0xFFFF;

    if ((Addr < Fb.Address) || (Addr >= Fb.Address + Fb.Length)) {
      continue;   // not scanning out of the splash buffer
    }

    if ((SRC_FORMAT_CPP (Format) != 3) || (Stride == 0)) {
      continue;   // already 32 bpp, or something we do not understand
    }

    // A right-half pipe of a split display can point into the middle of a
    // line: keep its pixel X/Y, rescale the byte offset.
    NewStride = Stride / 3 * 4;
    Offset    = Addr - (UINT32)Fb.Address;
    Addr      = (UINT32)Fb.Address + (Offset / Stride) * NewStride + ((Offset % Stride) / 3) * 4;

    RamoopsWriteString ("IstariSEC: pipe ");
    RamoopsWriteHex (mPipeOffsets[Index]);
    RamoopsWriteString (" fmt ");
    RamoopsWriteHex (Format);
    RamoopsWriteString (" stride ");
    RamoopsWriteHex (Stride);
    RamoopsWriteString ("\n");

    MmioWrite32 (Pipe + SSPP_SRC0_ADDR, Addr);
    MmioWrite32 (Pipe + SSPP_SRC_STRIDE_A, (MmioRead32 (Pipe + SSPP_SRC_STRIDE_A) & 0xFFFF0000) | NewStride);
    MmioWrite32 (Pipe + SSPP_SRC_FORMAT, SRC_FORMAT_XRGB8888);
    MmioWrite32 (Pipe + SSPP_SRC_UNPACK, SRC_UNPACK_BGRX);
    FlushMask |= mPipeFlushBits[Index];
  }

  if (FlushMask == 0) {
    return;   // nothing (left) to convert: no splash, or already done
  }

  // The 24 bpp picture is meaningless as 32 bpp: start from black. 64-bit
  // aligned stores only, the MMU is still off.
  Ptr = (UINT64 *)(UINTN)Fb.Address;
  End = (UINT64 *)(UINTN)(Fb.Address + Fb.Length);
  while (Ptr < End) {
    *Ptr++ = 0;
  }

  for (Ctl = 0; Ctl < MDP_NUM_CTL; Ctl++) {
    Layer = 0;
    for (Lm = 0; Lm < 5; Lm++) {
      Layer |= MmioRead32 (MDP_CTL (Ctl) + CTL_LAYER (Lm));
    }

    if (Layer == 0) {
      continue;   // CTL not driving any mixer
    }

    MmioWrite32 (MDP_CTL (Ctl) + CTL_FLUSH, FlushMask);
    if (MmioRead32 (MDP_CTL (Ctl) + CTL_OP_MODE) & CTL_OP_CMD_MODE) {
      CmdCtlMask |= 1U << Ctl;
    }
  }

  RamoopsWriteString ("IstariSEC: flush ");
  RamoopsWriteHex (FlushMask);
  RamoopsWriteString (" cmd-ctls ");
  RamoopsWriteHex (CmdCtlMask);
  RamoopsWriteString ("\n");

  if (CmdCtlMask == 0) {
    return;   // video mode: the flush takes effect at the next vsync
  }

  // Command mode: push one frame so the flush is applied...
  for (Ctl = 0; Ctl < MDP_NUM_CTL; Ctl++) {
    if (CmdCtlMask & (1U << Ctl)) {
      MmioWrite32 (MDP_CTL (Ctl) + CTL_START, 1);
    }
  }

  if (!FeaturePcdGet (PcdMdpAutoRefresh)) {
    return;
  }

  RamoopsWriteString ("IstariSEC: frame kicked\n");
  CrudeDelay (200000);     // >1 frame at uncached speed, no timer services yet

  // ...then let every tear-checked ping-pong re-trigger itself on each TE.
  for (Pp = 0; Pp < ARRAY_SIZE (mPpOffsets); Pp++) {
    RamoopsWriteString ("IstariSEC: pp ");
    RamoopsWriteHex (mPpOffsets[Pp]);
    RamoopsWriteString ("\n");
    if (MmioRead32 (MDSS_BASE + mPpOffsets[Pp] + PP_TEAR_CHECK_EN) & BIT0) {
      MmioWrite32 (MDSS_BASE + mPpOffsets[Pp] + PP_AUTOREFRESH_CONFIG, PP_AUTOREFRESH_EN | 1);
    }
  }

  for (Ctl = 0; Ctl < MDP_NUM_CTL; Ctl++) {
    if (CmdCtlMask & (1U << Ctl)) {
      MmioWrite32 (MDP_CTL (Ctl) + CTL_START, 1);
    }
  }
}

//
// Bring-up: hang detector + post-mortem log.
//
// APSS WDT (msm-watchdog v2, 32768 Hz): WDT0_RST +0x4, WDT0_EN +0x8,
// BARK +0x10, BITE +0x14. A bite is a warm reset, DRAM (and so the ramoops
// log) survives it; the next boot shows the previous log on screen.
//
#define UEFI_RUN_FLAG_ADDR   0xC00FF000          // LG ramoops_region (1 MiB, no-map), above the 0x80000 ramoops uses
#define UEFI_RUN_FLAG_MAGIC  0x214E555249464555ULL  // "UEFIRUN!"
#define APSS_WDT_BASE        0x09830000
#define WDT_RST              0x04
#define WDT_EN               0x08
#define WDT_BARK             0x10
#define WDT_BITE             0x14
#define WDT_HZ               32768

//
// BARK/BITE are 20-bit tick counts (max 0xFFFFF = 32 s at 32768 Hz). The first
// version wrote 35 s = 0x118000 into BITE, which the hardware truncated to
// 0x18000 = 3 s: every boot was reset 3 s after SEC, which looked like random
// "hangs" in whatever driver happened to run at that moment.
//
#define WDT_MAX_TICKS        0xFFFFF

STATIC
VOID
ArmHangWatchdog (
  IN UINT32  BarkSeconds,
  IN UINT32  BiteSeconds
  )
{
  UINT32  Bark = MIN (BarkSeconds * WDT_HZ, WDT_MAX_TICKS);
  UINT32  Bite = MIN (BiteSeconds * WDT_HZ, WDT_MAX_TICKS);

  MmioWrite32 (APSS_WDT_BASE + WDT_EN, 0);
  MmioWrite32 (APSS_WDT_BASE + WDT_BARK, Bark);
  MmioWrite32 (APSS_WDT_BASE + WDT_BITE, Bite);
  MmioWrite32 (APSS_WDT_BASE + WDT_RST, 1);
  MmioWrite32 (APSS_WDT_BASE + WDT_EN, 1);
}

//
// Bring-up: dump the MDP5 configuration aboot left (stock DT offsets,
// relative to MDSS 0x900000) into the ramoops log.
//
STATIC
VOID
DumpReg (
  IN CONST CHAR8  *Name,
  IN UINTN        Address
  )
{
  RamoopsWriteString (Name);
  RamoopsWriteString ("=");
  RamoopsWriteHex (MmioRead32 (Address));
  RamoopsWriteString (" ");
}

STATIC
VOID
DumpMdp (
  VOID
  )
{
  STATIC CONST UINT32  Lm[] = { 0x45000, 0x46000, 0x47000, 0x4A000 };
  UINTN                Index, Reg;
  UINTN                Base;

  for (Index = 0; Index < ARRAY_SIZE (mPipeOffsets); Index++) {
    Base = MDSS_BASE + mPipeOffsets[Index];
    if (MmioRead32 (Base + 0x14) == 0) {
      continue;   // SRC0_ADDR unset: pipe unused
    }

    RamoopsWriteString ("MDP pipe ");
    RamoopsWriteHex (mPipeOffsets[Index]);
    RamoopsWriteString (": ");
    DumpReg ("size", Base + 0x00);
    DumpReg ("img", Base + 0x04);
    DumpReg ("xy", Base + 0x08);
    DumpReg ("osize", Base + 0x0C);
    DumpReg ("oxy", Base + 0x10);
    DumpReg ("addr", Base + 0x14);
    DumpReg ("strA", Base + 0x24);
    DumpReg ("fmt", Base + 0x30);
    DumpReg ("unp", Base + 0x34);
    DumpReg ("op", Base + 0x38);
    RamoopsWriteString ("\n");
  }

  for (Index = 0; Index < 5; Index++) {
    Base = MDP_CTL (Index);
    RamoopsWriteString ("MDP ctl");
    RamoopsWriteHex (Index);
    RamoopsWriteString (": ");
    for (Reg = 0; Reg <= 0x20; Reg += 4) {
      DumpReg ("r", Base + Reg);
    }

    RamoopsWriteString ("\n");
  }

  for (Index = 0; Index < ARRAY_SIZE (Lm); Index++) {
    Base = MDSS_BASE + Lm[Index];
    RamoopsWriteString ("MDP lm ");
    RamoopsWriteHex (Lm[Index]);
    RamoopsWriteString (": ");
    DumpReg ("op", Base + 0x00);
    DumpReg ("osize", Base + 0x04);
    DumpReg ("bord", Base + 0x08);
    DumpReg ("s0op", Base + 0x20);
    DumpReg ("s0fg", Base + 0x24);
    RamoopsWriteString ("\n");
  }

  for (Index = 0; Index < ARRAY_SIZE (mPpOffsets); Index++) {
    Base = MDSS_BASE + mPpOffsets[Index];
    RamoopsWriteString ("MDP pp ");
    RamoopsWriteHex (mPpOffsets[Index]);
    RamoopsWriteString (": ");
    for (Reg = 0; Reg <= 0x30; Reg += 4) {
      DumpReg ("r", Base + Reg);
    }

    RamoopsWriteString ("\n");
  }
}

VOID
PlatformInitialize (
  VOID
  )
{
  DisableWatchDogTimer ();

  // Tell the combo shim that UEFI is running: if this boot dies and the
  // board warm-resets, the shim boots the bundled TWRP kernel instead, and
  // TWRP shows this log in /sys/fs/pstore/console-ramoops.
  *(volatile UINT64 *)(UINTN)UEFI_RUN_FLAG_ADDR = UEFI_RUN_FLAG_MAGIC;
  for (UINTN I = 0; I < 4; I++) {
    ((volatile UINT64 *)(UINTN)(UEFI_RUN_FLAG_ADDR + 0x100))[I] = 0;   // GIC debug counters
  }
  *(volatile UINT64 *)(UINTN)(UEFI_RUN_FLAG_ADDR + 0x200) = 0;          // MdpKick last-kick time

  // New log for this boot (survives a warm reset)
  RamoopsReset ();
  RamoopsWriteString ("IstariSEC: entered, x0/dtb not kept\n");

  // Hang detector: no petting anywhere, so a stuck boot bites in ~35 s and
  // the next boot shows this log. TODO: stop it once BDS is reached.
  ArmHangWatchdog (25, 31);
  RamoopsWriteString ("IstariSEC: hang watchdog armed (25 s bark, 31 s bite)\n");

  DumpMdp ();

  if (FeaturePcdGet (PcdMdpConvertTo32bpp)) {
    MdpConvertTo32bpp ();
    RamoopsWriteString ("IstariSEC: display done\n");
  } else {
    // Keep aboot's RGB888 pipeline (known good): black screen, one frame.
    EFI_MEMORY_REGION_DESCRIPTOR  Fb;
    if (!EFI_ERROR (LocateMemoryRegionByName ("Display Reserved", &Fb))) {
      UINT64  *Ptr = (UINT64 *)(UINTN)Fb.Address;
      UINT64  *End = (UINT64 *)(UINTN)(Fb.Address + Fb.Length);
      while (Ptr < End) {
        *Ptr++ = 0;
      }
    }

    MdpKickCommandModeFrame ();
    RamoopsWriteString ("IstariSEC: RGB888 kept, screen cleared\n");
  }
}
