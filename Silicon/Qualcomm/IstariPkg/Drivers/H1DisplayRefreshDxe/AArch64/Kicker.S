//
// Display kicker for the LG G5 command-mode panel (LG4946, split DSI), run by
// a spare CPU core (PSCI CPU_ON, MMU and caches off) for UEFI and the OS.
//
// Every frame period (20 ms):
//   1. wait until both ping-pongs reported the previous frame done
//      (MDP INTR_STATUS 0x901014 bits 8/9; a frame takes ~12 ms), 100 ms max;
//   2. acknowledge them (INTR_CLEAR 0x901018) - a CTL_START while PP_DONE is
//      still pending wedges that CTL and freezes its half of the panel;
//   3. CTL_START on CTL0 and CTL1 (both in command mode, set up by aboot).
//
// Counters in LG's ramoops carve-out (uncached), read by the UEFI log:
//   0xC00FF300 kicks, 0xC00FF340 frames done, 0xC00FF348 timeouts,
//   0xC00FF310 if non-zero: 16 ASCII hex digits in the ramoops log to keep
//   updated with the kick count (shows how long an OS ran before a reset),
//   0xC00FF330 non-zero = paused.
//
// Position independent; the DXE copies [H1KickerStart, H1KickerEnd) into
// reserved memory.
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
  add   x8, x1, #0x200          // CTL1 base
  ldr   x16, 13f                // counters
  ldr   x27, 19f                // MDP INTR_EN (STATUS +4, CLEAR +8)
  mov   w7, #1
  mrs   x2, cntpct_el0
1:
  isb
  mrs   x3, cntpct_el0
  sub   x4, x3, x2
  ldr   x5, 10f                 // frame period
  cmp   x4, x5
  b.lo  1b

  ldr   x26, [x16, #0x30]       // paused?
  cbnz  x26, 1b

  ldr   x17, [x16]              // kick counter
  add   x17, x17, #1
  str   x17, [x16]
  ldr   x18, [x16, #0x10]       // hex digits in the log to update
  cbz   x18, 6f
  mov   x19, #60
7:
  lsr   x20, x17, x19
  and   x20, x20, #0xF
  cmp   x20, #10
  add   x21, x20, #'0'
  add   x22, x20, #('a' - 10)
  csel  x20, x21, x22, lo
  strb  w20, [x18], #1
  subs  x19, x19, #4
  b.ge  7b
6:
  mrs   x28, cntpct_el0         // wait for PP0/PP1 DONE
2:
  ldr   w6, [x27, #4]
  and   w6, w6, #0x300
  cmp   w6, #0x300
  b.eq  3f
  isb
  mrs   x29, cntpct_el0
  sub   x29, x29, x28
  ldr   x23, 21f                // 100 ms
  cmp   x29, x23
  b.lo  2b
  ldr   x29, [x16, #0x48]       // timeouts
  add   x29, x29, #1
  str   x29, [x16, #0x48]
  b     4f
3:
  ldr   x29, [x16, #0x40]       // frames done
  add   x29, x29, #1
  str   x29, [x16, #0x40]
4:
  mov   w6, #0x300
  str   w6, [x27, #8]           // acknowledge
  dsb   sy
  str   w7, [x1, #0x1c]         // CTL0 START
  str   w7, [x8, #0x1c]         // CTL1 START
  dsb   sy
  mrs   x2, cntpct_el0          // next period counts from this kick
  b     1b

.p2align 3
9:  .quad 0x00902000            // CTL0 (stock DT qcom,mdss-ctl-off 0x2000)
10: .quad 384000                // 20 ms of the 19.2 MHz counter
13: .quad 0xC00FF300
19: .quad 0x00901010
21: .quad 1920000               // 100 ms
ASM_PFX (H1KickerEnd):
