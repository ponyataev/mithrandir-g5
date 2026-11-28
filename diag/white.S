// Diagnostic "kernel" for LG aboot: proves whether aboot jumps to our code.
// ARM64 Image header (same layout as BootShim), then:
//   disable APSS WDT, fill cont_splash_mem (RGB888 as aboot left it) with
//   COLOR, kick CTL_START on every command-mode CTL, spin forever.
// Result on the phone: COLOR + no reboot  => aboot runs our code.
        .text
        .globl _start
_start:
        b       code
        .word   0
        .quad   0x80000          // text_offset
        .quad   image_end - _start
        .quad   0                // flags
        .quad   0, 0, 0
        .ascii  "ARM\x64"
        .word   0
code:
        // WDT0_EN = 0
        ldr     x0, =0x09830008
        str     wzr, [x0]
        // fill 1440*2560*3 bytes with 0xFF (or COLOR byte)
        ldr     x0, =0x83401000
        ldr     x1, =(1440*2560*3)
        add     x1, x0, x1
        ldr     x2, =COLOR
1:      str     x2, [x0], #8
        cmp     x0, x1
        b.lo    1b
        // CTL n at 0x902000 + n*0x200: OP_MODE +0x14 (bit17 = cmd), START +0x1c
        ldr     x0, =0x00902000
        mov     x3, #5
2:      ldr     w4, [x0, #0x14]
        tbz     w4, #17, 3f
        mov     w5, #1
        str     w5, [x0, #0x1c]
3:      add     x0, x0, #0x200
        subs    x3, x3, #1
        b.ne    2b
        // keep kicking (command mode panel needs a START per frame)
4:      ldr     x0, =0x00902000
        mov     x3, #5
5:      ldr     w4, [x0, #0x14]
        tbz     w4, #17, 6f
        mov     w5, #1
        str     w5, [x0, #0x1c]
6:      add     x0, x0, #0x200
        subs    x3, x3, #1
        b.ne    5b
        ldr     x6, =2000000
7:      subs    x6, x6, #1
        b.ne    7b
        b       4b
        .ltorg
        .balign 16
image_end:
