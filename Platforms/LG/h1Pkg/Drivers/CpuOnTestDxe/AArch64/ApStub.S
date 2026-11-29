//
// Secondary-core probe stub: entered by PSCI CPU_ON with MMU/caches off and
// x0 = context id = address of this core's result slot (uncached memory).
// Records MPIDR, CurrentEL, SCTLR and a magic, then CPU_OFF.
//
// SPDX-License-Identifier: BSD-2-Clause-Patent
//
#include <AsmMacroLib.h>

.text
.p2align 4
GCC_ASM_EXPORT (H1ApStubStart)
GCC_ASM_EXPORT (H1ApStubEnd)

ASM_PFX (H1ApStubStart):
  mrs   x1, mpidr_el1
  str   x1, [x0]
  mrs   x1, CurrentEL
  str   x1, [x0, #8]
  mrs   x1, sctlr_el1
  str   x1, [x0, #24]
  movz  x1, #0x600D
  str   x1, [x0, #16]
  dsb   sy
  movz  x0, #0x0002
  movk  x0, #0x8400, lsl #16    // PSCI CPU_OFF
  smc   #0
1:
  wfe
  b     1b
ASM_PFX (H1ApStubEnd):
