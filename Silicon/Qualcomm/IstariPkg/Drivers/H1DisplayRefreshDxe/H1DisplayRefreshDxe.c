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

  // (MeasureFrame () found: PP0/PP1 DONE ~12 ms after a START, INTR at 0x901010.)
  *(volatile UINT64 *)(UINTN)0xC00FF340 = 0;
  *(volatile UINT64 *)(UINTN)0xC00FF348 = 0;

  // Bring-up: start the kicker now, so its liveness shows up in the UEFI log.
  *(volatile UINT64 *)(UINTN)0xC00FF300 = 0;
  *(volatile UINT64 *)(UINTN)0xC00FF310 = 0;
  *(volatile UINT64 *)(UINTN)0xC00FF318 = 0;   // AP probe off until ExitBootServices
  *(volatile UINT64 *)(UINTN)0xC00FF350 = 0;   // no OS watchdog unless BringupMarker arms it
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
