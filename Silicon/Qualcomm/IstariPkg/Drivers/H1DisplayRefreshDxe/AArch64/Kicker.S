//
// Display kicker for the command-mode panel, run by a spare CPU core after
// ExitBootServices (PSCI CPU_ON, MMU and caches off): every 20 ms write
// CTL_START on CTL0/CTL1 when they are in command mode. Bring-up: every 25
// kicks (0.5 s) toggle a 256x256 red/green block at the bottom-right of the XRGB8888
// GOP buffer, so a blinking block proves the core is alive. Position
// independent; the DXE copies [H1KickerStart, H1KickerEnd) into reserved memory.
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
  mov   x9, #0                  // kick counter
  mov   x10, #0                 // square colour
  mrs   x2, cntpct_el0
1:
  isb
  mrs   x3, cntpct_el0
  sub   x4, x3, x2
  ldr   x5, 10f                 // kick period (19.2 MHz counter)
  cmp   x4, x5
  b.lo  1b
  mov   x2, x3

  ldr   x16, 13f              // bring-up: total kick counter for the UEFI log
  ldr   x17, [x16]
  add   x17, x17, #1
  str   x17, [x16]
  ldr   x18, [x16, #0x10]     // if set: 16 ASCII hex digits in the ramoops log to update
  cbz   x18, 6f
  mov   x19, #60              // shift for the top nibble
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
  ldr   x26, [x16, #0x30]   // bring-up: pause flag (0xC00FF330)
  cbnz  x26, 1b
  add   x9, x9, #1
  cmp   x9, #10
  b.lo  4f
  mov   x9, #0
  // toggle red / green (BGRX: red = 0x00FF0000, green = 0x0000FF00)
  ldr   x20, 14f
  ldr   x21, 15f
  cmp   x10, x20
  csel  x10, x21, x20, eq
  ldr   x11, 11f                // bottom-left block: red / green
  bl    9998f
  // bottom-right block: blue / white, toggling with the left one
  ldr   x22, 16f
  ldr   x23, 17f
  cmp   x10, x20
  csel  x24, x22, x23, eq
  mov   x25, x10
  mov   x10, x24
  ldr   x11, 18f
  bl    9998f
  mov   x10, x25
  b     4f

  // fill 256 x 256 pixels at x11 with x10 (two pixels per store)
9998:
  mov   x12, #256
3:
  mov   x13, x11
  mov   x14, #128
5:
  str   x10, [x13], #8
  subs  x14, x14, #1
  b.ne  5b
  ldr   x15, 12f                // stride 1440 * 4
  add   x11, x11, x15
  subs  x12, x12, #1
  b.ne  3b
  ret
4:
  // Record what this core reads back (bring-up), then kick both CTLs
  // unconditionally: aboot sets both up in command mode (MDP state dump).
  ldr   w6, [x1, #0x14]         // CTL0 OP_MODE
  str   w6, [x16, #0x20]
  add   x8, x1, #0x200
  ldr   w6, [x8, #0x14]         // CTL1 OP_MODE
  str   w6, [x16, #0x24]
  str   w7, [x1, #0x1c]         // CTL0 START
  str   w7, [x8, #0x1c]         // CTL1 START
  dsb   sy
  b     1b

.p2align 3
9:  .quad 0x00902000
10: .quad 960000                 // 50 ms: a full command-mode frame takes > 20 ms
11: .quad (0x83401000 + (2560 - 256) * 5760)                       // bottom-left 256x256
18: .quad (0x83401000 + (2560 - 256) * 5760 + (1440 - 256) * 4)   // bottom-right 256x256
12: .quad 5760
13: .quad 0xC00FF300
14: .quad 0x00FF000000FF0000     // two red pixels
15: .quad 0x0000FF000000FF00     // two green pixels
16: .quad 0x000000FF000000FF     // two blue pixels
17: .quad 0x00FFFFFF00FFFFFF     // two white pixels
ASM_PFX (H1KickerEnd):
