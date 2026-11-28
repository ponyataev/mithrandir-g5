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
#include <Library/ArmLib.h>

STATIC UINTN  mBeat;

STATIC
VOID
EFIAPI
OnHeartbeat (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  mBeat++;
  DEBUG ((DEBUG_ERROR, "BringupMarker: heartbeat %u\n", mBeat));
}

STATIC
VOID
EFIAPI
OnMilestone (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  DEBUG ((DEBUG_ERROR, "BringupMarker: %a\n", (CHAR8 *)Context));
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

  gBS->CreateEventEx (EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnMilestone, "EndOfDxe", &gEfiEndOfDxeEventGroupGuid, &Event);
  EfiCreateEventReadyToBootEx (TPL_CALLBACK, OnMilestone, "ReadyToBoot", &Event);
  gBS->CreateEventEx (EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnMilestone, "ExitBootServices", &gEfiEventExitBootServicesGuid, &Event);

  {
    UINT64  Frq, Cnt;
    __asm__ volatile ("mrs %0, cntfrq_el0" : "=r" (Frq));
    __asm__ volatile ("isb; mrs %0, cntpct_el0" : "=r" (Cnt));
    DEBUG ((DEBUG_ERROR, "BringupMarker: CNTFRQ_EL0=%lu CNTPCT=%lu TPL test...\n", Frq, Cnt));
  }

  gBS->Stall (100000);
  DEBUG ((DEBUG_ERROR, "BringupMarker: Stall(100 ms) returned\n"));

  {
    UINT64  Start, Now;
    UINTN   Printed = 0;

    if (!EFI_ERROR (gBS->CreateEvent (EVT_TIMER | EVT_NOTIFY_SIGNAL, TPL_CALLBACK, OnHeartbeat, NULL, &Event))) {
      gBS->SetTimer (Event, TimerPeriodic, EFI_TIMER_PERIOD_SECONDS (1));
    }

    DEBUG ((DEBUG_ERROR, "BringupMarker: periodic event armed, spinning 3 s on CNTVCT\n"));
    __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r" (Start));
    do {
      __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r" (Now));
      if ((Now - Start) / 19200000 > Printed) {
        Printed++;
        DEBUG ((DEBUG_ERROR, "BringupMarker: spin %u s, beats %u, DAIF %lx\n", Printed, mBeat, ArmGetInterruptState ()));
      }
    } while (Now - Start < 3ULL * 19200000);
  }

  return EFI_SUCCESS;
}
