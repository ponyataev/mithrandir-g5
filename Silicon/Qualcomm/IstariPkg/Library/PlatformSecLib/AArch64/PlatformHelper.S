//
// Copyright (c) 2012-2013, ARM Limited. All rights reserved.
// SPDX-License-Identifier: BSD-2-Clause-Patent
//
// Bring-up marker: the very first code of the FD paints the TOP half of the
// LG G5 splash buffer white (RGB888, the format aboot left) and pushes a few
// frames to the command-mode panel. No stack yet: scratch registers only.
//

#include <AsmMacroLib.h>

#define FB_BASE      0x83401000
#define FB_HALF      (1440 * 1280 * 3)
#define CTL0_BASE    0x00902000

ASM_FUNC (PlatformAssemblyInitialize)
  mov   x9, x30

  // APSS WDT0_EN = 0 (also done again in PlatformInitialize)
  ldr   x0, =0x09830008
  str   wzr, [x0]

  ldr   x0, =FB_BASE
  ldr   x1, =FB_HALF
  add   x1, x0, x1
  mov   x2, #-1
1:
  str   x2, [x0], #8
  cmp   x0, x1
  b.lo  1b

  // 8 rounds of CTL_START on every command-mode CTL, ~same pacing as the
  // white diagnostic image that worked.
  mov   x7, #8
2:
  ldr   x0, =CTL0_BASE
  mov   x3, #5
3:
  ldr   w4, [x0, #0x14]
  tbz   w4, #17, 4f
  mov   w5, #1
  str   w5, [x0, #0x1c]
4:
  add   x0, x0, #0x200
  subs  x3, x3, #1
  b.ne  3b
  ldr   x6, =2000000
5:
  subs  x6, x6, #1
  b.ne  5b
  subs  x7, x7, #1
  b.ne  2b

  mov   x30, x9
  ret

.ltorg
