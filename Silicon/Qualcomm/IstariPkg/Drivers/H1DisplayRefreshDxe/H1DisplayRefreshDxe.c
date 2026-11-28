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
#include <MdpKick.h>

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
EFIAPI
OnExitBootServices (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  gBS->SetTimer (mRefreshEvent, TimerCancel, 0);
  MdpKickCommandModeFrame ();   // last frame for the OS loader's handover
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

  gBS->SetTimer (mRefreshEvent, TimerPeriodic, EFI_TIMER_PERIOD_MILLISECONDS (33));
  gBS->CreateEventEx (EVT_NOTIFY_SIGNAL, TPL_NOTIFY, OnExitBootServices, NULL, &gEfiEventExitBootServicesGuid, &ExitEvent);
  DEBUG ((DEBUG_ERROR, "H1DisplayRefresh: command-mode panel refresh every 33 ms\n"));
  return EFI_SUCCESS;
}
