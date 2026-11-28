//
// Display kicker for the command-mode panel, run by a spare CPU core after
// ExitBootServices (PSCI CPU_ON, MMU and caches off): every 20 ms write
// CTL_START on CTL0/CTL1 when they are in command mode. Position independent;
// the DXE copies [H1KickerStart, H1KickerEnd) into reserved memory.
//
// SPDX-License-Identifier: BSD-2-Clause-Patent
//
#include <AsmMacroLib.h>

.text
.p2align 4
GCC_ASM_EXPORT (H1KickerStart)
GCC_ASM_EXPORT (H1KickerEnd)

ASM_PFX (H1KickerStart):
  ldr   x1, 9f                  // CTL0 base
  mov   w7, #1
  mrs   x2, cntpct_el0
1:
  isb
  mrs   x3, cntpct_el0
  sub   x4, x3, x2
  ldr   x5, 10f                 // 20 ms of the 19.2 MHz counter
  cmp   x4, x5
  b.lo  1b
  mov   x2, x3

  ldr   w6, [x1, #0x14]         // CTL0 OP_MODE
  tbz   w6, #17, 2f
  str   w7, [x1, #0x1c]         // CTL0 START
2:
  add   x8, x1, #0x200
  ldr   w6, [x8, #0x14]         // CTL1 OP_MODE
  tbz   w6, #17, 1b
  str   w7, [x8, #0x1c]         // CTL1 START
  b     1b

.p2align 3
9:  .quad 0x00902000
10: .quad 384000
ASM_PFX (H1KickerEnd):
