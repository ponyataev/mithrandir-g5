/** @file
 *  Keeps a command-mode panel (LG G5 LG4946) showing the GOP framebuffer:
 *  pushes a frame every 33 ms (never closer than 20 ms to the previous one,
 *  see MdpKick.h) until ExitBootServices.
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 **/

#include <Uefi.h>
#include <Library/DebugLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/ArmSmcLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/MemoryAllocationLib.h>
#include <MdpKick.h>

// Spare core for the post-ExitBootServices display kicker; the MADT lists
// only the other three cores, so the OS never tries to start this one.
#define KICKER_MPIDR          0x101
#define PSCI_CPU_ON_AARCH64   0xC4000003

extern UINT8  H1KickerStart[];
extern UINT8  H1KickerEnd[];

STATIC VOID  *mKickerCode;

STATIC EFI_EVENT  mRefreshEvent;

STATIC
VOID
EFIAPI
OnRefresh (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  MdpKickIfIdle ();
}

STATIC
VOID
StartKicker (
  VOID
  )
{
  ARM_SMC_ARGS  Args;

  if (mKickerCode == NULL) {
    return;
  }

  // Hand the panel refresh to the spare core (PSCI CPU_ON).
  ZeroMem (&Args, sizeof (Args));
  Args.Arg0 = PSCI_CPU_ON_AARCH64;
  Args.Arg1 = KICKER_MPIDR;
  Args.Arg2 = (UINTN)mKickerCode;
  Args.Arg3 = 0;
  ArmCallSmc (&Args);
  DEBUG ((DEBUG_ERROR, "H1DisplayRefresh: kicker core 0x%x started at 0x%p: PSCI 0x%lx\n", KICKER_MPIDR, mKickerCode, Args.Arg0));
}

STATIC
VOID
EFIAPI
OnExitBootServices (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  gBS->SetTimer (mRefreshEvent, TimerCancel, 0);


}

//
// Bring-up: how long does one command-mode frame take, and which MDP
// interrupt status bits report it? (MDP base 0x901000: INTR_EN +0x110,
// INTR_STATUS +0x114, INTR_CLEAR +0x118.) Runs before the kicker starts.
//
STATIC
VOID
MeasureFrame (
  VOID
  )
{
  STATIC CONST UINTN  EnCand[] = { 0x901010, 0x900110, 0x901110 };   // INTR_EN candidates
  UINTN               C, Try, Bit;
  UINT64              T0, Now;
  UINT32              Status, Seen;
  UINT32              FirstMs[32];

  for (C = 0; C < ARRAY_SIZE (EnCand); C++) {
    UINTN  En = EnCand[C], St = En + 4, Clr = En + 8;

    MmioWrite32 (En, 0xFFFFFFFF);
    DEBUG ((DEBUG_ERROR, "H1DisplayRefresh: EN@0x%x readback 0x%x STATUS 0x%x\n", En, MmioRead32 (En), MmioRead32 (St)));
    for (Try = 0; Try < 2; Try++) {
      MmioWrite32 (Clr, 0xFFFFFFFF);
      gBS->Stall (200 * 1000);
      MmioWrite32 (Clr, 0xFFFFFFFF);
      Seen = 0;
      for (Bit = 0; Bit < 32; Bit++) {
        FirstMs[Bit] = 0;
      }

      *(volatile UINT64 *)(UINTN)MDP_KICK_LAST_ADDR = 0;
      MdpKickCommandModeFrame ();
      __asm__ volatile ("isb; mrs %0, cntpct_el0" : "=r" (T0));
      do {
        __asm__ volatile ("isb; mrs %0, cntpct_el0" : "=r" (Now));
        Status = MmioRead32 (St);
        for (Bit = 0; Bit < 32; Bit++) {
          if ((Status & (1U << Bit)) && !(Seen & (1U << Bit))) {
            FirstMs[Bit] = (UINT32)((Now - T0) / 19200) + 1;
          }
        }

        Seen |= Status;
      } while (Now - T0 < 400ULL * 19200);

      DEBUG ((DEBUG_ERROR, "H1DisplayRefresh:   kick %u: STATUS bits 0x%08x\n", Try, Seen));
      for (Bit = 0; Bit < 32; Bit++) {
        if (Seen & (1U << Bit)) {
          DEBUG ((DEBUG_ERROR, "H1DisplayRefresh:     bit %u after %u ms\n", Bit, FirstMs[Bit] - 1));
        }
      }
    }

    MmioWrite32 (En, 0);
    MmioWrite32 (Clr, 0xFFFFFFFF);
  }
}

EFI_STATUS
EFIAPI
H1DisplayRefreshEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  EFI_EVENT   ExitEvent;

  Status = gBS->CreateEvent (EVT_TIMER | EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnRefresh, NULL, &mRefreshEvent);
  if (EFI_ERROR (Status)) {
    return Status;
  }


  // Reserved page for the kicker loop the spare core runs after the OS took over.
  mKickerCode = AllocateReservedPages (1);
  if (mKickerCode != NULL) {
    CopyMem (mKickerCode, H1KickerStart, (UINTN)(H1KickerEnd - H1KickerStart));
    WriteBackDataCacheRange (mKickerCode, EFI_PAGE_SIZE);   // the core starts with caches off
    InvalidateInstructionCacheRange (mKickerCode, EFI_PAGE_SIZE);
  }

  MeasureFrame ();

  // Bring-up: start the kicker now, so its liveness shows up in the UEFI log.
  *(volatile UINT64 *)(UINTN)0xC00FF300 = 0;
  *(volatile UINT64 *)(UINTN)0xC00FF310 = 0;
  *(volatile UINT64 *)(UINTN)0xC00FF330 = 0;   // kicker not paused
  StartKicker ();
  if (mKickerCode != NULL) {
    // Only the kicker core pushes frames from now on (two sources tear).
    *(volatile UINT64 *)MDP_AUTOREFRESH_FLAG = 1;
  } else {
    gBS->SetTimer (mRefreshEvent, TimerPeriodic, EFI_TIMER_PERIOD_MILLISECONDS (33));
  }
  gBS->CreateEventEx (EVT_NOTIFY_SIGNAL, TPL_NOTIFY, OnExitBootServices, NULL, &gEfiEventExitBootServicesGuid, &ExitEvent);
  DEBUG ((DEBUG_ERROR, "H1DisplayRefresh: command-mode panel refresh every 33 ms\n"));
  return EFI_SUCCESS;
}
