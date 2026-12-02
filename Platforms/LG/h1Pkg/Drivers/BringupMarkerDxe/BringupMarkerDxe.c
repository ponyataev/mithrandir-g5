/** @file
 *  Bring-up marker: logs DXE milestones and a heartbeat every 5 s, so a
 *  ramoops log tells "idle in BDS" apart from "hung".
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 **/

#include <Uefi.h>
#include <Guid/EventGroup.h>
#include <Library/DebugLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/IoLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <MdpKick.h>
#include <Library/ArmLib.h>
#include <Protocol/HardwareInterrupt.h>
#include <Protocol/UsbIo.h>
#include <RamoopsLog.h>

STATIC volatile UINTN  mBeat;
STATIC volatile UINTN  mInNotify;
STATIC EFI_HARDWARE_INTERRUPT_PROTOCOL  *mHw;
STATIC EFI_EVENT                        mAutoRebootTimer;

#define WDT_BARK_INTID  60    // DT qcom,wdt@9830000 interrupts <0 0x1c ...> -> SPI 28

STATIC
VOID
EFIAPI
OnWdtBark (
  IN HARDWARE_INTERRUPT_SOURCE  Source,
  IN EFI_SYSTEM_CONTEXT         SystemContext
  )
{
  volatile UINT64  *Dbg = (volatile UINT64 *)(UINTN)0xC00FF100;

  DEBUG ((DEBUG_ERROR, "BringupMarker: WDT BARK: ELR=0x%lx SPSR=0x%lx SP=0x%lx LR=0x%lx beats %u in-notify %u irqs %lu depth %lu max %lu last %lu\n",
          SystemContext.SystemContextAArch64->ELR, SystemContext.SystemContextAArch64->SPSR,
          SystemContext.SystemContextAArch64->SP, SystemContext.SystemContextAArch64->LR,
          mBeat, mInNotify, Dbg[0], Dbg[1], Dbg[2], Dbg[3]));
  // No pet here: the bite a few seconds later must reset the board, so the
  // combo shim boots TWRP and this log can be read.
  mHw->EndOfInterrupt (mHw, Source);
}

STATIC
VOID
EFIAPI
OnHeartbeat (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  mInNotify++;
  mBeat++;     // no printing from timer context (test)
  mInNotify--;
}


//
// Clean warm reset 15 s after EndOfDxe: the combo shim then boots TWRP (log in
// pstore). A watchdog bite instead makes LG's aboot sometimes stop on its red
// crash screen. The SEC hang watchdog is stopped first.
//
STATIC
VOID
EFIAPI
OnAutoReboot (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  // A PSCI reset left bit errors in the ramoops log (DRAM not kept in self
  // refresh); a watchdog bite keeps DRAM intact. Before biting, record what
  // decides the boot path (crash/dload vs normal) and ask for a normal one.
  // (TCSR_BOOT_MISC_DETECT at 0x7B3000 is secure-only: reading it hangs.)
  DEBUG ((DEBUG_ERROR, "BringupMarker: before reboot: IMEM[0]=0x%x IMEM[4]=0x%x dload_type=0x%x restart_reason=0x%x\n",
          MmioRead32 (0x066BF000), MmioRead32 (0x066BF004), MmioRead32 (0x066BF018), MmioRead32 (0x066BF65C)));
  DEBUG ((DEBUG_ERROR, "BringupMarker: kicker core kicks so far: %lu\n", *(volatile UINT64 *)(UINTN)0xC00FF300));
  MmioWrite32 (0x066BF65C, 0x77665501);   // restart reason: normal reboot
  DEBUG ((DEBUG_ERROR, "BringupMarker: bring-up auto reboot (WDT bite) -> TWRP\n"));

  MmioWrite32 (0x09830008, 0);            // WDT0_EN = 0
  MmioWrite32 (0x09830010, 0xFFFFF);      // bark: far away
  MmioWrite32 (0x09830014, 0x100);        // bite: ~8 ms
  MmioWrite32 (0x09830004, 1);            // reset count
  MmioWrite32 (0x09830008, 1);            // enable
  for ( ; ; ) {
  }
}

STATIC
VOID
EFIAPI
OnEndOfDxe (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  DEBUG ((DEBUG_ERROR, "BringupMarker: EndOfDxe, auto reboot in 15 s\n"));
  if (!EFI_ERROR (gBS->CreateEvent (EVT_TIMER | EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnAutoReboot, NULL, &mAutoRebootTimer))) {
    gBS->SetTimer (mAutoRebootTimer, TimerRelative, EFI_TIMER_PERIOD_SECONDS (15));
  }
}

//
// An OS loader is about to run: the SEC hang watchdog would kill it, and the
// 15 s auto reboot is too short for bootmgr to read a 300 MB boot.wim.
//
STATIC
VOID
LogUsbDevices (
  VOID
  )
{
  EFI_HANDLE                *Handles;
  UINTN                     Count, Index;
  EFI_USB_IO_PROTOCOL       *UsbIo;
  EFI_USB_DEVICE_DESCRIPTOR Dev;
  EFI_USB_INTERFACE_DESCRIPTOR If;

  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiUsbIoProtocolGuid, NULL, &Count, &Handles))) {
    DEBUG ((DEBUG_ERROR, "BringupMarker: USB devices: none\n"));
    return;
  }

  DEBUG ((DEBUG_ERROR, "BringupMarker: USB interfaces: %u\n", Count));
  for (Index = 0; Index < Count; Index++) {
    if (EFI_ERROR (gBS->HandleProtocol (Handles[Index], &gEfiUsbIoProtocolGuid, (VOID **)&UsbIo))) {
      continue;
    }

    if (!EFI_ERROR (UsbIo->UsbGetDeviceDescriptor (UsbIo, &Dev)) &&
        !EFI_ERROR (UsbIo->UsbGetInterfaceDescriptor (UsbIo, &If))) {
      DEBUG ((DEBUG_ERROR, "BringupMarker:   %04x:%04x class %02x/%02x/%02x\n",
              Dev.IdVendor, Dev.IdProduct, If.InterfaceClass, If.InterfaceSubClass, If.InterfaceProtocol));
    }
  }

  gBS->FreePool (Handles);
}

STATIC
VOID
EFIAPI
OnReadyToBoot (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  MmioWrite32 (0x09830008, 0);   // APSS WDT0_EN = 0
  if (mAutoRebootTimer != NULL) {
    gBS->SetTimer (mAutoRebootTimer, TimerRelative, EFI_TIMER_PERIOD_SECONDS (120));
  }

  LogUsbDevices ();

#ifdef H1_STOP_BEFORE_OS
  DEBUG ((DEBUG_ERROR, "BringupMarker: diagnostic build, not starting the OS: kicker kicks %lu, CTL0/1 OP_MODE seen by kicker 0x%x/0x%x\n",
          *(volatile UINT64 *)(UINTN)0xC00FF300, *(volatile UINT32 *)(UINTN)0xC00FF320, *(volatile UINT32 *)(UINTN)0xC00FF324));
  {
    // 1) Did the kicker's framebuffer writes reach DRAM? (bottom-right block)
    UINTN   Block = 0x83401000 + (2560 - 256) * 5760 + (1440 - 256) * 4;
    UINTN   Round;

    for (Round = 0; Round < 3; Round++) {
      InvalidateDataCacheRange ((VOID *)Block, 64);
      DEBUG ((DEBUG_ERROR, "BringupMarker: block pixel 0x%08x (kicks %lu)\n",
              MmioRead32 (Block), *(volatile UINT64 *)(UINTN)0xC00FF300));
      gBS->Stall (300 * 1000);
    }

    // 2) Measure a command-mode frame: pause the kicker, then from CPU0 kick
    //    both CTLs and watch the MDP interrupt status (MDP base 0x901000:
    //    INTR_EN +0x110, INTR_STATUS +0x114, INTR_CLEAR +0x118).
    {
      UINTN   Try, Bit;
      UINT64  T0, Now;
      UINT32  Status, Seen;
      UINT32  FirstMs[32];

      *(volatile UINT64 *)(UINTN)0xC00FF330 = 1;   // pause the kicker
      gBS->Stall (300 * 1000);
      DEBUG ((DEBUG_ERROR, "BringupMarker: INTR_EN=0x%x INTR_STATUS=0x%x\n", MmioRead32 (0x901110), MmioRead32 (0x901114)));
      MmioWrite32 (0x901110, 0xFFFFFFFF);          // latch everything (no GIC routing in UEFI)
      for (Try = 0; Try < 4; Try++) {
        MmioWrite32 (0x901118, 0xFFFFFFFF);
        gBS->Stall (5 * 1000);
        Seen = 0;
        for (Bit = 0; Bit < 32; Bit++) {
          FirstMs[Bit] = 0;
        }

        *(volatile UINT64 *)MDP_AUTOREFRESH_FLAG = 0;
        *(volatile UINT64 *)(UINTN)MDP_KICK_LAST_ADDR = 0;
        MdpKickCommandModeFrame ();
        __asm__ volatile ("isb; mrs %0, cntpct_el0" : "=r" (T0));
        do {
          __asm__ volatile ("isb; mrs %0, cntpct_el0" : "=r" (Now));
          Status = MmioRead32 (0x901114);
          for (Bit = 0; Bit < 32; Bit++) {
            if ((Status & (1U << Bit)) && !(Seen & (1U << Bit))) {
              FirstMs[Bit] = (UINT32)((Now - T0) / 19200) + 1;
            }
          }

          Seen |= Status;
        } while (Now - T0 < 400ULL * 19200);

        DEBUG ((DEBUG_ERROR, "BringupMarker: kick %u: INTR bits seen 0x%08x\n", Try, Seen));
        for (Bit = 0; Bit < 32; Bit++) {
          if (Seen & (1U << Bit)) {
            DEBUG ((DEBUG_ERROR, "BringupMarker:   bit %u first after %u ms\n", Bit, FirstMs[Bit] - 1));
          }
        }
      }

      *(volatile UINT64 *)MDP_AUTOREFRESH_FLAG = 1;
      *(volatile UINT64 *)(UINTN)0xC00FF330 = 0;   // resume the kicker
    }
  }

  DEBUG ((DEBUG_ERROR, "BringupMarker: kicker frames done %lu, timeouts %lu\n",
          *(volatile UINT64 *)(UINTN)0xC00FF340, *(volatile UINT64 *)(UINTN)0xC00FF348));
  OnAutoReboot (NULL, NULL);
#endif

  DEBUG ((DEBUG_ERROR, "BringupMarker: ReadyToBoot: watchdog off, auto reboot in 120 s, kicker kicks %lu, kicker reads CTL0/1 OP_MODE 0x%x/0x%x\n", *(volatile UINT64 *)(UINTN)0xC00FF300, *(volatile UINT32 *)(UINTN)0xC00FF320, *(volatile UINT32 *)(UINTN)0xC00FF324));
}

STATIC
VOID
EFIAPI
OnExitBootServices (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  MmioWrite32 (0x09830008, 0);
  if (mAutoRebootTimer != NULL) {
    gBS->SetTimer (mAutoRebootTimer, TimerCancel, 0);
  }

#ifdef H1_OS_WATCHDOG
  // Diagnostic: let the APSS watchdog bite ~30 s into the OS (warm reset, DRAM
  // kept), so a hung OS comes back to TWRP with this log. Bark is set beyond
  // the bite: the OS never sees the bark interrupt.
  MmioWrite32 (0x09830010, 0xFFFFF);      // bark
  MmioWrite32 (0x09830014, 0xF0000);      // bite: 0xF0000 / 32768 Hz = 30 s
  MmioWrite32 (0x09830004, 1);            // reset count
  MmioWrite32 (0x09830008, 1);            // enable
  MmioWrite32 (0x066BF65C, 0x77665501);   // restart reason: normal reboot
  // The kicker core pets it for 60 s more and switches it off once the OS
  // starts xHCI (booted past the spinner): a hang bites ~90 s into the OS.
  *(volatile UINT64 *)(UINTN)0xC00FF358 = 0;
  *(volatile UINT64 *)(UINTN)0xC00FF350 = *(volatile UINT64 *)(UINTN)0xC00FF300 + 3000;
  DEBUG ((DEBUG_ERROR, "BringupMarker: diagnostic OS watchdog: bites ~90 s into the OS unless xHCI starts\n"));
#endif

  DEBUG ((DEBUG_ERROR, "BringupMarker: ExitBootServices: handing over to the OS, kicker kicks %lu\n", *(volatile UINT64 *)(UINTN)0xC00FF300));
  {
    // Placeholder the kicker core keeps overwriting with its kick count
    // (20 ms each) after the OS took over: TWRP's pstore then shows how
    // long the OS ran before the board reset.
    volatile RAMOOPS_BUFFER_HEADER  *Hdr = (volatile RAMOOPS_BUFFER_HEADER *)RAMOOPS_CONSOLE_BASE;

    RamoopsWriteString ("BringupMarker: kicker kicks at OS reset (hex, 20 ms each): ");
    *(volatile UINT64 *)(UINTN)0xC00FF310 = RAMOOPS_CONSOLE_BASE + RAMOOPS_HDR + Hdr->Start;
    RamoopsWriteString ("0000000000000000\n");
    RamoopsWriteString ("BringupMarker: AP probe at OS reset, GICR ISENABLER0 0x1:0x100 then GICR_WAKER 0x1:0x100, xHCI-run kick: ");
    *(volatile UINT64 *)(UINTN)0xC00FF318 = RAMOOPS_CONSOLE_BASE + RAMOOPS_HDR + Hdr->Start;
    RamoopsWriteString ("0000000000000000 0000000000000000 0000000000000000\n");
  }
}

EFI_STATUS
EFIAPI
BringupMarkerEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_EVENT  Event;

  DEBUG ((DEBUG_ERROR, "BringupMarker: loaded\n"));
  {
    if (!EFI_ERROR (gBS->LocateProtocol (&gHardwareInterruptProtocolGuid, NULL, (VOID **)&mHw))) {
      DEBUG ((DEBUG_ERROR, "BringupMarker: WDT bark handler: %r\n", mHw->RegisterInterruptSource (mHw, WDT_BARK_INTID, OnWdtBark)));
    }

  }
  {
    volatile UINT64  *Dbg = (volatile UINT64 *)(UINTN)0xC00FF100;
    DEBUG ((DEBUG_ERROR, "BringupMarker: irqs so far %lu depth %lu max %lu last %lu\n", Dbg[0], Dbg[1], Dbg[2], Dbg[3]));
  }

  gBS->CreateEventEx (EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnEndOfDxe, NULL, &gEfiEndOfDxeEventGroupGuid, &Event);
  EfiCreateEventReadyToBootEx (TPL_CALLBACK, OnReadyToBoot, NULL, &Event);
  gBS->CreateEventEx (EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnExitBootServices, NULL, &gEfiEventExitBootServicesGuid, &Event);

  if (!EFI_ERROR (gBS->CreateEvent (EVT_TIMER | EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnHeartbeat, NULL, &Event))) {
    gBS->SetTimer (Event, TimerPeriodic, EFI_TIMER_PERIOD_SECONDS (1));
  }

  return EFI_SUCCESS;
}
