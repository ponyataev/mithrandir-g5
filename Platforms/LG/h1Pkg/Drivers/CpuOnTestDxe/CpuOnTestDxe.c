/** @file
  Diagnostic: can PSCI CPU_ON start the secondary cores Windows uses?

  For MPIDR 0x1 and 0x100 (0x101 runs the display kicker) start a stub that
  records MPIDR/CurrentEL/SCTLR_EL1 in an uncached slot and does CPU_OFF;
  log PSCI return codes, the slot and AFFINITY_INFO afterwards. Also logs
  each GIC redistributor's affinity (GICR_TYPER) to check the MADT GICR map.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include <Uefi.h>
#include <Library/ArmSmcLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>

#define PSCI_VERSION          0x84000000
#define PSCI_CPU_ON           0xC4000003
#define PSCI_AFFINITY_INFO    0xC4000004
#define PSCI_FEATURES         0x8400000A
#define SLOT_BASE             0xC00FF400UL    // ramoops carve-out, uncached
#define GICR_BASE             0x09C00000UL

extern UINT8  H1ApStubStart[];
extern UINT8  H1ApStubEnd[];

STATIC
UINTN
Psci (
  UINTN  Fn,
  UINTN  A1,
  UINTN  A2,
  UINTN  A3
  )
{
  ARM_SMC_ARGS  Args;

  ZeroMem (&Args, sizeof (Args));
  Args.Arg0 = Fn;
  Args.Arg1 = A1;
  Args.Arg2 = A2;
  Args.Arg3 = A3;
  ArmCallSmc (&Args);
  return Args.Arg0;
}

EFI_STATUS
EFIAPI
CpuOnTestEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  STATIC CONST UINTN  Mpidrs[] = { 0x1, 0x100 };
  VOID                *Code;
  UINTN               Index;
  UINTN               Ms;
  UINTN               Ret;
  UINTN               CurEl;
  volatile UINT64     *Slot;

  __asm__ volatile ("mrs %0, CurrentEL" : "=r" (CurEl));
  DEBUG ((DEBUG_ERROR, "CpuOnTest: BSP CurrentEL=%lx PSCI version 0x%lx, CPU_SUSPEND feature 0x%lx, CPU_ON feature 0x%lx\n",
          CurEl >> 2, Psci (PSCI_VERSION, 0, 0, 0), Psci (PSCI_FEATURES, 0xC4000001, 0, 0),
          Psci (PSCI_FEATURES, PSCI_CPU_ON, 0, 0)));

  for (Index = 0; Index < 4; Index++) {
    UINT64  Typer = MmioRead64 (GICR_BASE + Index * 0x20000 + 0x8);
    DEBUG ((DEBUG_ERROR, "CpuOnTest: GICR frame %u @0x%lx TYPER=0x%016lx (affinity 0x%x%s)\n",
            Index, GICR_BASE + Index * 0x20000, Typer, (UINT32)(Typer >> 32), (Typer & BIT4) ? ", last" : ""));
  }

  for (Index = 0; Index < 4; Index++) {
    DEBUG ((DEBUG_ERROR, "CpuOnTest: AFFINITY_INFO(0x%x) = %ld\n",
            (Index >> 1) << 8 | (Index & 1), (INTN)Psci (PSCI_AFFINITY_INFO, (Index >> 1) << 8 | (Index & 1), 0, 0)));
  }

  Code = AllocateReservedPages (1);
  if (Code == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  CopyMem (Code, H1ApStubStart, (UINTN)(H1ApStubEnd - H1ApStubStart));
  WriteBackDataCacheRange (Code, EFI_PAGE_SIZE);
  InvalidateInstructionCacheRange (Code, EFI_PAGE_SIZE);

  for (Index = 0; Index < ARRAY_SIZE (Mpidrs); Index++) {
    Slot = (volatile UINT64 *)(SLOT_BASE + Index * 0x20);
    Slot[0] = Slot[1] = Slot[2] = Slot[3] = 0;
    DEBUG ((DEBUG_ERROR, "CpuOnTest: CPU_ON 0x%lx entry 0x%p ctx 0x%p ...\n", Mpidrs[Index], Code, Slot));
    Ret = Psci (PSCI_CPU_ON, Mpidrs[Index], (UINTN)Code, (UINTN)Slot);
    DEBUG ((DEBUG_ERROR, "CpuOnTest: CPU_ON 0x%lx returned %ld\n", Mpidrs[Index], (INTN)Ret));
    for (Ms = 0; Ms < 200 && Slot[2] != 0x600D; Ms++) {
      gBS->Stall (1000);
    }

    DEBUG ((DEBUG_ERROR, "CpuOnTest: core 0x%lx after %u ms: magic 0x%lx MPIDR 0x%lx EL%lu SCTLR_EL1 0x%lx\n",
            Mpidrs[Index], Ms, Slot[2], Slot[0], Slot[1] >> 2, Slot[3]));
    for (Ms = 0; Ms < 100; Ms++) {
      Ret = Psci (PSCI_AFFINITY_INFO, Mpidrs[Index], 0, 0);
      if (Ret == 1) {
        break;
      }

      gBS->Stall (1000);
    }

    DEBUG ((DEBUG_ERROR, "CpuOnTest: core 0x%lx AFFINITY_INFO %ld after %u ms\n", Mpidrs[Index], (INTN)Ret, Ms));
  }

  return EFI_SUCCESS;
}
