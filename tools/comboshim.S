// Combo shim: one boot image carries the TWRP kernel and the UEFI FD.
//
// LG aboot loads the "kernel" (TWRP Image with code0 patched to branch
// here) at 0x80080000 and enters it with x0 = DTB, x1..x3 = 0.
//   * UEFI-run flag set   -> the last UEFI attempt died and the board
//                            warm-reset: clear the flag, boot TWRP (its log
//                            is in ramoops -> /sys/fs/pstore/console-ramoops)
//   * flag not set        -> jump to the UEFI FD right after this page
// x0..x3 are preserved for the kernel.
//
// SPDX-License-Identifier: BSD-2-Clause-Patent

        .text
        .globl _shim
_shim:
        ldr     x4, =FLAG_ADDR
        ldr     x5, [x4]
        ldr     x6, =FLAG_MAGIC
        cmp     x5, x6
        b.ne    1f

        str     xzr, [x4]               // next boot tries UEFI again
        dsb     sy
        adr     x7, _shim
        ldr     x8, =SHIM_OFFSET
        sub     x7, x7, x8              // start of the TWRP Image
        add     x7, x7, #4              // code1: "b stext"
        br      x7

1:      adr     x7, _shim
        add     x7, x7, #0x1000         // FD, linked at FD_BASE
        br      x7

        .ltorg
