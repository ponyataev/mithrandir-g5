/** @file
 *  Bring-up: replace the UEFI ResetSystem runtime service with an endless
 *  loop, so an OS that reboots through UEFI after a fatal error stays on its
 *  last screen (the display kicker core keeps refreshing the panel).
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 **/

#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

STATIC EFI_RESET_SYSTEM  mOriginalReset;
STATIC volatile BOOLEAN  mOsRunning;

STATIC
VOID
EFIAPI
TrapResetSystem (
  IN EFI_RESET_TYPE  ResetType,
  IN EFI_STATUS      ResetStatus,
  IN UINTN           DataSize,
  IN VOID            *ResetData OPTIONAL
  )
{
  if (!mOsRunning) {
    mOriginalReset (ResetType, ResetStatus, DataSize, ResetData);   // UEFI itself may still reboot
    return;
  }

  for ( ; ; ) {
    CpuPause ();
  }
}

STATIC
VOID
EFIAPI
OnExitBootServices (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  mOsRunning = TRUE;
}

EFI_STATUS
EFIAPI
ResetTrapEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_EVENT  Event;

  mOriginalReset     = gRT->ResetSystem;
  gRT->ResetSystem   = TrapResetSystem;
  gRT->Hdr.CRC32     = 0;
  gBS->CalculateCrc32 (gRT, gRT->Hdr.HeaderSize, &gRT->Hdr.CRC32);
  gBS->CreateEventEx (EVT_NOTIFY_SIGNAL, TPL_NOTIFY, OnExitBootServices, NULL, &gEfiEventExitBootServicesGuid, &Event);
  DEBUG ((DEBUG_ERROR, "ResetTrap: ResetSystem trapped after ExitBootServices\n"));
  return EFI_SUCCESS;
}
