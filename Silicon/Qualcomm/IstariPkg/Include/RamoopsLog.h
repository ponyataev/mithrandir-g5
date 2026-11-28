/** @file
 *
 *  Log into the Linux pstore/ramoops console zone, so that the next Linux
 *  boot (TWRP, Android) shows it in /sys/fs/pstore/console-ramoops.
 *
 *  LG G5 stock DT: ramoops mem-address 0xC0000000, mem-size 0x80000,
 *  console-size 0x40000, ftrace-size 0x40000, record-size 0x1000. With
 *  those numbers the dump area is empty, so the console zone starts at
 *  0xC0000000. Zone layout = struct persistent_ram_buffer (3.18, no ECC):
 *    u32 sig ("DBGC"), u32 start (next write offset), u32 size (valid bytes),
 *    u8 data[zone - 12]   (circular)
 *
 *  The region must be mapped uncached (MemoryMapLib), so nothing is lost in
 *  the caches when the board resets.
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#ifndef _RAMOOPS_LOG_H_
#define _RAMOOPS_LOG_H_

#include <Base.h>

#define RAMOOPS_CONSOLE_BASE  0xC0000000UL
#define RAMOOPS_CONSOLE_SIZE  0x40000U
#define RAMOOPS_SIG           0x43474244U   // "DBGC"
#define RAMOOPS_HDR           12U
#define RAMOOPS_CAP           (RAMOOPS_CONSOLE_SIZE - RAMOOPS_HDR)

typedef struct {
  UINT32  Sig;
  UINT32  Start;
  UINT32  Size;
} RAMOOPS_BUFFER_HEADER;

STATIC inline
VOID
RamoopsReset (
  VOID
  )
{
  volatile RAMOOPS_BUFFER_HEADER  *Hdr = (volatile RAMOOPS_BUFFER_HEADER *)RAMOOPS_CONSOLE_BASE;

  Hdr->Sig   = RAMOOPS_SIG;
  Hdr->Start = 0;
  Hdr->Size  = 0;
}

STATIC inline
VOID
RamoopsWrite (
  IN CONST CHAR8  *Buffer,
  IN UINTN        Length
  )
{
  volatile RAMOOPS_BUFFER_HEADER  *Hdr  = (volatile RAMOOPS_BUFFER_HEADER *)RAMOOPS_CONSOLE_BASE;
  volatile UINT8                  *Data = (volatile UINT8 *)(RAMOOPS_CONSOLE_BASE + RAMOOPS_HDR);
  UINT32                          Pos, Size;

  if ((Hdr->Sig != RAMOOPS_SIG) || (Hdr->Start >= RAMOOPS_CAP) || (Hdr->Size > RAMOOPS_CAP)) {
    RamoopsReset ();
  }

  Pos  = Hdr->Start;
  Size = Hdr->Size;
  while (Length--) {
    // New line: prefix "[sss.mmm] " seconds since power-on (CNTPCT, 19.2 MHz)
    if ((Pos == 0) || (Data[Pos - 1] == '\n')) {
      UINT64  Ticks, Ms;
      CHAR8   Stamp[12];
      UINTN   I;

      __asm__ volatile ("isb; mrs %0, cntpct_el0" : "=r" (Ticks));
      Ms       = Ticks / 19200;
      Stamp[0] = '[';
      Stamp[1] = (CHAR8)('0' + (Ms / 100000) % 10);
      Stamp[2] = (CHAR8)('0' + (Ms / 10000) % 10);
      Stamp[3] = (CHAR8)('0' + (Ms / 1000) % 10);
      Stamp[4] = '.';
      Stamp[5] = (CHAR8)('0' + (Ms / 100) % 10);
      Stamp[6] = (CHAR8)('0' + (Ms / 10) % 10);
      Stamp[7] = (CHAR8)('0' + Ms % 10);
      Stamp[8] = ']';
      Stamp[9] = ' ';
      for (I = 0; I < 10; I++) {
        Data[Pos] = (UINT8)Stamp[I];
        Pos       = (Pos + 1 == RAMOOPS_CAP) ? 0 : Pos + 1;
        if (Size < RAMOOPS_CAP) {
          Size++;
        }
      }
    }

    Data[Pos] = (UINT8)*Buffer++;
    Pos       = (Pos + 1 == RAMOOPS_CAP) ? 0 : Pos + 1;
    if (Size < RAMOOPS_CAP) {
      Size++;
    }
  }

  // Two aligned 32-bit stores (Start is at +4: a 64-bit store would be
  // unaligned, which faults while the MMU is off).
  Hdr->Size  = Size;
  Hdr->Start = Pos;
}

STATIC inline
VOID
RamoopsWriteString (
  IN CONST CHAR8  *String
  )
{
  UINTN  Length = 0;

  while (String[Length] != '\0') {
    Length++;
  }

  RamoopsWrite (String, Length);
}

STATIC inline
VOID
RamoopsWriteHex (
  IN UINT64  Value
  )
{
  CHAR8  Text[19];
  INTN   Index;

  Text[0] = '0';
  Text[1] = 'x';
  for (Index = 0; Index < 16; Index++) {
    UINT8  Nibble = (UINT8)((Value >> ((15 - Index) * 4)) & 0xF);
    Text[2 + Index] = (CHAR8)(Nibble < 10 ? '0' + Nibble : 'a' + Nibble - 10);
  }

  Text[18] = '\0';
  RamoopsWriteString (Text);
}

#endif /* _RAMOOPS_LOG_H_ */
