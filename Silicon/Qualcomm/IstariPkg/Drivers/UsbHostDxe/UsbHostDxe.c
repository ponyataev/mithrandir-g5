/** @file
 *
 *  MSM8996 primary USB (DWC3 at 0x6A00000) in host mode, USB 2.0 only:
 *    1. VBUS 5 V from the PMI8994 SMBCHG OTG boost (SID 2);
 *    2. USB30 GDSC, master 120 MHz / mock UTMI 19.2 MHz, branch clocks;
 *    3. QUSB2 PHY (0x7411000) reset + init table, wait for PLL lock;
 *    4. DWC3: UTMI clock as PIPE clock (no QMP PHY), core soft reset, host;
 *    5. register the xHCI as a non-discoverable PCI device for XhciDxe.
 *  The controller stays configured after ExitBootServices, so Windows can
 *  drive it with its inbox xHCI driver (ACPI PNP0D10 in the DSDT).
 *
 *  Register values: mainline Linux 6.19 gcc-msm8996.c, phy-qcom-qusb2.c,
 *  dwc3-qcom.c / dwc3 core.h; QUSB2 table identical to the stock LG DT
 *  qcom,qusb-phy-init-seq; VBUS from downstream qpnp-smbcharger.c.
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#include <Uefi.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/Msm8996SpmiLib.h>
#include <Library/NonDiscoverableDeviceRegistrationLib.h>
#include <Library/UefiBootServicesTableLib.h>

#define GCC_BASE                  0x00300000UL
#define GCC_USB_30_BCR            (GCC_BASE + 0x0F000)
#define GCC_USB30_GDSCR           (GCC_BASE + 0x0F004)
#define GCC_USB30_MASTER_CBCR     (GCC_BASE + 0x0F008)
#define GCC_USB30_SLEEP_CBCR      (GCC_BASE + 0x0F00C)
#define GCC_USB30_MOCK_UTMI_CBCR  (GCC_BASE + 0x0F010)
#define GCC_USB30_MASTER_RCGR     (GCC_BASE + 0x0F014)
#define GCC_USB30_MOCK_UTMI_RCGR  (GCC_BASE + 0x0F028)
#define GCC_SYS_NOC_USB3_AXI_CBCR (GCC_BASE + 0x0F03C)
#define GCC_QUSB2PHY_PRIM_BCR     (GCC_BASE + 0x12038)
#define GCC_USB_PHY_CFG_AHB2PHY   (GCC_BASE + 0x6A004)
#define GCC_AGGRE2_USB3_AXI_CBCR  (GCC_BASE + 0x83018)
#define GCC_RX1_USB2_CLKREF       (GCC_BASE + 0x88018)

#define QUSB2_BASE                0x07411000UL
#define QUSB2_PLL_TEST            0x04
#define QUSB2_PLL_TUNE            0x08
#define QUSB2_PLL_USER_CTL1       0x0C
#define QUSB2_PLL_USER_CTL2       0x10
#define QUSB2_PLL_PWR_CTRL        0x18
#define QUSB2_PLL_AUTOPGM_CTL1    0x1C
#define QUSB2_PLL_STATUS          0x38
#define QUSB2_PORT_TUNE1          0x80
#define QUSB2_PORT_TUNE2          0x84
#define QUSB2_PORT_TUNE3          0x88
#define QUSB2_PORT_TUNE4          0x8C
#define QUSB2_PORT_TEST2          0x9C
#define QUSB2_PORT_POWERDOWN      0xB4
#define QUSB2_CLK_REF_SEL         BIT7
#define QUSB2_PLL_LOCKED          BIT5
#define QUSB2_DISABLE_CTRL        (BIT5 | BIT1 | BIT0)   // CLAMP_N_EN | FREEZIO_N | POWER_DOWN

#define DWC3_BASE                 0x06A00000UL
#define DWC3_GCTL                 (DWC3_BASE + 0xC110)
#define DWC3_GSNPSID              (DWC3_BASE + 0xC120)
#define DWC3_GUSB2PHYCFG          (DWC3_BASE + 0xC200)
#define DWC3_GUSB3PIPECTL         (DWC3_BASE + 0xC2C0)
#define QSCRATCH_BASE             0x06AF8800UL
#define QSCRATCH_GENERAL_CFG      (QSCRATCH_BASE + 0x08)

#define PMI8994_SID               2
#define SMBCHG_OTG_SEC_ACCESS     0x11D0
#define SMBCHG_OTG_CFG            0x11F1
#define SMBCHG_BAT_IF_CMD_CHG     0x1242

STATIC
VOID
EnableBranch (
  IN UINTN        Cbcr,
  IN CONST CHAR8  *Name
  )
{
  UINTN  Wait;

  MmioOr32 (Cbcr, BIT0);
  for (Wait = 0; Wait < 200 && (MmioRead32 (Cbcr) & BIT31); Wait++) {
    gBS->Stall (10);
  }

  DEBUG ((DEBUG_ERROR, "UsbHost: clk %a CBCR=0x%08x%a\n", Name, MmioRead32 (Cbcr),
          (MmioRead32 (Cbcr) & BIT31) ? " (still OFF)" : ""));
}

STATIC
VOID
SetRcg (
  IN UINTN   Rcgr,
  IN UINT32  Cfg
  )
{
  UINTN  Wait;

  MmioWrite32 (Rcgr + 4, Cfg);
  MmioOr32 (Rcgr, BIT0);   // UPDATE
  for (Wait = 0; Wait < 500 && (MmioRead32 (Rcgr) & BIT0); Wait++) {
    gBS->Stall (2);
  }
}

STATIC
UINT8
PmiRd (
  IN UINT16  Addr
  )
{
  UINT8  Val = 0xEE;

  if (EFI_ERROR (Msm8996SpmiRead (PMI8994_SID, Addr, &Val, 1))) {
    return 0xEE;
  }

  return Val;
}

STATIC
EFI_STATUS
PmiSecWrite (
  IN UINT16  Addr,
  IN UINT8   Val
  )
{
  UINT8       Key = 0xA5;
  EFI_STATUS  Status;

  Status = Msm8996SpmiWrite (PMI8994_SID, (UINT16)((Addr & 0xFF00) | 0xD0), &Key, 1);
  Status |= Msm8996SpmiWrite (PMI8994_SID, Addr, &Val, 1);
  return Status;
}

//
// APPS-side view of a PMIC peripheral: arbiter channel and its owner EE.
//
STATIC
VOID
DumpPeriph (
  IN UINT8  Sid,
  IN UINT8  Periph
  )
{
  UINT16  Ppid = (UINT16)((Sid << 8) | Periph);
  UINTN   Chan;
  UINT32  Own = 0xFFFFFFFF;
  UINT8   Regs[4] = { 0xEE, 0xEE, 0xEE, 0xEE };

  for (Chan = 0; Chan < 512; Chan++) {
    if (((MmioRead32 (0x0400F000 + 0x800 + 4 * Chan) >> 8) & 0xFFF) == Ppid) {
      Own = MmioRead32 (0x0400A000 + 0x700 + 4 * Chan);
      break;
    }
  }

  Msm8996SpmiRead (Sid, (UINT16)((Periph << 8) | 0x04), &Regs[0], 2);
  Msm8996SpmiRead (Sid, (UINT16)((Periph << 8) | 0x08), &Regs[2], 2);
  DEBUG ((
    DEBUG_ERROR,
    "UsbHost: periph %x:%02x chan %u owner 0x%x type %02x/%02x sts %02x %02x\n",
    Sid, Periph, Chan, Own, Regs[0], Regs[1], Regs[2], Regs[3]
    ));
}

STATIC
VOID
DumpSmbchg (
  IN CONST CHAR8  *When
  )
{
  STATIC CONST UINT16  Regs[] = {
    0x1008, 0x1009, 0x100A, 0x100B, 0x100C, 0x100D, 0x100E, 0x1010,   // chgr
    0x1108, 0x1109, 0x110A, 0x110B, 0x1110, 0x11F1,                   // otg
    0x1208, 0x1209, 0x1210, 0x1242,                                   // bat-if
    0x1306, 0x1307, 0x1308, 0x1309, 0x130A, 0x130B, 0x1310, 0x1340, 0x1341, 0x13F1, 0x13F2, 0x13F3,
    0x1608, 0x1609, 0x1610
  };
  UINTN  Index;

  DEBUG ((DEBUG_ERROR, "UsbHost: PMI8994 %a:", When));
  for (Index = 0; Index < ARRAY_SIZE (Regs); Index++) {
    DEBUG ((DEBUG_ERROR, " %04x=%02x", Regs[Index], PmiRd (Regs[Index])));
  }

  DEBUG ((DEBUG_ERROR, "\n"));
}

STATIC
VOID
WatchOtg (
  IN CONST CHAR8  *What
  )
{
  UINTN  Ms;

  for (Ms = 0; Ms <= 100; Ms += 20) {
    DEBUG ((
      DEBUG_ERROR,
      "UsbHost: VBUS %a t=%u: CMD_CHG=%02x OTG_CFG=%02x otg_rt=%02x usb_rt=%02x usb_sts=%02x %02x\n",
      What, Ms, PmiRd (SMBCHG_BAT_IF_CMD_CHG), PmiRd (SMBCHG_OTG_CFG),
      PmiRd (0x1110), PmiRd (0x1310), PmiRd (0x1307), PmiRd (0x1309)
      ));
    gBS->Stall (20 * 1000);
  }
}

STATIC
VOID
EnableVbus (
  VOID
  )
{
  UINT8       Val;
  EFI_STATUS  Status;
  UINT8       Rev[4];

  Msm8996SpmiRead (PMI8994_SID, 0x0100, Rev, 4);
  DEBUG ((DEBUG_ERROR, "UsbHost: PMI REVID %02x %02x %02x %02x\n", Rev[0], Rev[1], Rev[2], Rev[3]));
  DumpPeriph (PMI8994_SID, 0x01);
  DumpPeriph (PMI8994_SID, 0x10);
  DumpPeriph (PMI8994_SID, 0x11);
  DumpPeriph (PMI8994_SID, 0x12);
  DumpPeriph (PMI8994_SID, 0x13);
  DumpPeriph (PMI8994_SID, 0x16);
  DumpPeriph (PMI8994_SID, 0xC4);             // PMI GPIO5 (usb_otg_vreg switch)
  DumpPeriph (PMI8994_SID + 1, 0xA0);         // 5V boost (BSTB, RPM resource)

  DumpSmbchg ("before");

  // 1) Command control with RID detection off: the G5's Type-C port has no
  //    ID pin, an RID-gated OTG_EN would be cleared by hardware.
  Status = PmiSecWrite (SMBCHG_OTG_CFG, (UINT8)(PmiRd (SMBCHG_OTG_CFG) & ~0x0C));
  DEBUG ((DEBUG_ERROR, "UsbHost: OTG_CFG cmd/RID-off write %r -> %02x\n", Status, PmiRd (SMBCHG_OTG_CFG)));

  Val    = BIT0;
  Status = Msm8996SpmiWrite (PMI8994_SID, SMBCHG_BAT_IF_CMD_CHG, &Val, 1);
  DEBUG ((DEBUG_ERROR, "UsbHost: OTG_EN write %r\n", Status));
  WatchOtg ("cmd");

  if ((PmiRd (SMBCHG_BAT_IF_CMD_CHG) & BIT0) == 0) {
    // 2) Command control, RID enabled (hardware default family)
    PmiSecWrite (SMBCHG_OTG_CFG, (UINT8)((PmiRd (SMBCHG_OTG_CFG) & ~0x0C) | 0x08));
    Val = BIT0;
    Msm8996SpmiWrite (PMI8994_SID, SMBCHG_BAT_IF_CMD_CHG, &Val, 1);
    WatchOtg ("cmd+rid");
  }

  DumpSmbchg ("after");
}

STATIC
EFI_STATUS
InitQusb2 (
  VOID
  )
{
  UINT32  PllTest;
  UINT8   PllStatus;

  MmioOr32 (GCC_QUSB2PHY_PRIM_BCR, BIT0);
  gBS->Stall (150);
  MmioAnd32 (GCC_QUSB2PHY_PRIM_BCR, ~(UINT32)BIT0);
  gBS->Stall (150);

  MmioOr32 (QUSB2_BASE + QUSB2_PORT_POWERDOWN, QUSB2_DISABLE_CTRL);
  PllTest = MmioRead32 (QUSB2_BASE + QUSB2_PLL_TEST);

  MmioWrite32 (QUSB2_BASE + QUSB2_PORT_TUNE1, 0xF8);
  MmioWrite32 (QUSB2_BASE + QUSB2_PORT_TUNE2, 0xB3);
  MmioWrite32 (QUSB2_BASE + QUSB2_PORT_TUNE3, 0x83);
  MmioWrite32 (QUSB2_BASE + QUSB2_PORT_TUNE4, 0xC0);
  MmioWrite32 (QUSB2_BASE + QUSB2_PLL_TUNE, 0x30);
  MmioWrite32 (QUSB2_BASE + QUSB2_PLL_USER_CTL1, 0x79);
  MmioWrite32 (QUSB2_BASE + QUSB2_PLL_USER_CTL2, 0x21);
  MmioWrite32 (QUSB2_BASE + QUSB2_PORT_TEST2, 0x14);
  MmioWrite32 (QUSB2_BASE + QUSB2_PLL_AUTOPGM_CTL1, 0x9F);
  MmioWrite32 (QUSB2_BASE + QUSB2_PLL_PWR_CTRL, 0x00);

  MmioAnd32 (QUSB2_BASE + QUSB2_PORT_POWERDOWN, ~(UINT32)BIT0);   // power up
  gBS->Stall (200);

  // Single-ended reference clock first (mainline default for msm8996),
  // differential CXO (GCC RX1_USB2_CLKREF) as the fallback.
  MmioWrite32 (QUSB2_BASE + QUSB2_PLL_TEST, PllTest | QUSB2_CLK_REF_SEL);
  gBS->Stall (200);
  PllStatus = MmioRead8 (QUSB2_BASE + QUSB2_PLL_STATUS);
  DEBUG ((DEBUG_ERROR, "UsbHost: QUSB2 single-ended ref: PLL_STATUS=0x%02x\n", PllStatus));
  if (!(PllStatus & QUSB2_PLL_LOCKED)) {
    MmioWrite32 (QUSB2_BASE + QUSB2_PLL_TEST, PllTest & ~(UINT32)QUSB2_CLK_REF_SEL);
    gBS->Stall (200);
    PllStatus = MmioRead8 (QUSB2_BASE + QUSB2_PLL_STATUS);
    DEBUG ((DEBUG_ERROR, "UsbHost: QUSB2 differential ref: PLL_STATUS=0x%02x\n", PllStatus));
  }

  return (PllStatus & QUSB2_PLL_LOCKED) ? EFI_SUCCESS : EFI_DEVICE_ERROR;
}

STATIC
VOID
InitDwc3Host (
  VOID
  )
{
  // No USB3 (QMP) PHY: let the controller use the UTMI clock as PIPE clock
  MmioOr32 (QSCRATCH_GENERAL_CFG, BIT8);           // PIPE_UTMI_CLK_DIS
  gBS->Stall (200);
  MmioOr32 (QSCRATCH_GENERAL_CFG, BIT0 | BIT3);    // PIPE_UTMI_CLK_SEL | PIPE3_PHYSTATUS_SW
  gBS->Stall (200);
  MmioAnd32 (QSCRATCH_GENERAL_CFG, ~(UINT32)BIT8);

  // Core + PHY interface soft reset
  MmioOr32 (DWC3_GCTL, BIT11);                      // CORESOFTRESET
  MmioOr32 (DWC3_GUSB2PHYCFG, BIT31);
  MmioOr32 (DWC3_GUSB3PIPECTL, BIT31);
  gBS->Stall (1000);
  MmioAnd32 (DWC3_GUSB2PHYCFG, ~(UINT32)BIT31);
  MmioAnd32 (DWC3_GUSB3PIPECTL, ~(UINT32)BIT31);
  gBS->Stall (1000);
  MmioAnd32 (DWC3_GCTL, ~(UINT32)BIT11);
  gBS->Stall (1000);

  // snps,dis_u2_susphy_quirk + dis_enblslpm_quirk (mainline msm8996.dtsi)
  MmioAnd32 (DWC3_GUSB2PHYCFG, ~(UINT32)(BIT6 | BIT8));
  // Host mode (PRTCAPDIR = 1)
  MmioWrite32 (DWC3_GCTL, (MmioRead32 (DWC3_GCTL) & ~(UINT32)(3 << 12)) | (1 << 12));

  DEBUG ((DEBUG_ERROR, "UsbHost: DWC3 GSNPSID=0x%08x GCTL=0x%08x GUSB2PHYCFG=0x%08x GUSB3PIPECTL=0x%08x\n",
          MmioRead32 (DWC3_GSNPSID), MmioRead32 (DWC3_GCTL), MmioRead32 (DWC3_GUSB2PHYCFG), MmioRead32 (DWC3_GUSB3PIPECTL)));
  DEBUG ((DEBUG_ERROR, "UsbHost: xHCI CAPLENGTH/HCIVERSION=0x%08x HCSPARAMS1=0x%08x\n",
          MmioRead32 (DWC3_BASE), MmioRead32 (DWC3_BASE + 4)));
}

EFI_STATUS
EFIAPI
UsbHostDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  UINTN       Wait;

  EnableVbus ();

  // USB30 power domain
  MmioAnd32 (GCC_USB30_GDSCR, ~(UINT32)BIT0);      // SW_COLLAPSE off
  for (Wait = 0; Wait < 1000 && !(MmioRead32 (GCC_USB30_GDSCR) & BIT31); Wait++) {
    gBS->Stall (10);
  }

  DEBUG ((DEBUG_ERROR, "UsbHost: USB30 GDSCR=0x%08x\n", MmioRead32 (GCC_USB30_GDSCR)));

  // master 120 MHz = GPLL0 (src 1) / 5; mock UTMI 19.2 MHz = XO (src 0) / 1
  SetRcg (GCC_USB30_MASTER_RCGR, (1 << 8) | (2 * 5 - 1));
  SetRcg (GCC_USB30_MOCK_UTMI_RCGR, 0);

  EnableBranch (GCC_SYS_NOC_USB3_AXI_CBCR, "sys_noc_usb3_axi");
  EnableBranch (GCC_AGGRE2_USB3_AXI_CBCR, "aggre2_usb3_axi");
  EnableBranch (GCC_USB30_MASTER_CBCR, "usb30_master");
  EnableBranch (GCC_USB30_SLEEP_CBCR, "usb30_sleep");
  EnableBranch (GCC_USB30_MOCK_UTMI_CBCR, "usb30_mock_utmi");
  EnableBranch (GCC_USB_PHY_CFG_AHB2PHY, "usb_phy_cfg_ahb2phy");
  EnableBranch (GCC_RX1_USB2_CLKREF, "rx1_usb2_clkref");

  // Controller block reset
  MmioOr32 (GCC_USB_30_BCR, BIT0);
  gBS->Stall (100);
  MmioAnd32 (GCC_USB_30_BCR, ~(UINT32)BIT0);
  gBS->Stall (100);

  Status = InitQusb2 ();
  DEBUG ((DEBUG_ERROR, "UsbHost: QUSB2 PHY: %r\n", Status));

  InitDwc3Host ();

  Status = RegisterNonDiscoverableMmioDevice (
             0,                                  // Mu: unique id
             NonDiscoverableDeviceTypeXhci,
             NonDiscoverableDeviceDmaTypeNonCoherent,
             NULL,
             NULL,
             1,
             (UINTN)DWC3_BASE,
             (UINTN)SIZE_1MB
             );
  DEBUG ((DEBUG_ERROR, "UsbHost: xHCI registered: %r\n", Status));
  return EFI_SUCCESS;
}
