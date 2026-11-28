/** @file
 *
 *  Push one frame to a command-mode panel: write CTL_START on every MDP5
 *  CTL that aboot left in command mode (the path the white diagnostic image
 *  proved on the LG G5). Offsets: stock DT qcom,mdss-ctl-off, MDSS 0x900000.
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 **/

#ifndef _MDP_KICK_H_
#define _MDP_KICK_H_

#include <Library/IoLib.h>

#define MDP_KICK_CTL_BASE     0x00902000UL
#define MDP_KICK_CTL_STRIDE   0x200
#define MDP_KICK_CTL_COUNT    5
#define MDP_KICK_OP_MODE      0x14
#define MDP_KICK_START        0x1C
#define MDP_KICK_CMD_MODE     BIT17

// A command-mode frame of the 1440x2560 dual-DSI panel takes ~16 ms to go
// out; a CTL_START in the middle of a transfer tears it (the panel then shows
// pieces of old and new frames). Space the kicks by at least one frame. The
// time of the last kick is shared by every module through uncached RAM in
// LG's ramoops carve-out (next to the UEFI-run flag).
#define MDP_KICK_LAST_ADDR    0xC00FF200UL
#define MDP_KICK_MIN_TICKS    (20 * 19200)   // 20 ms of the 19.2 MHz counter

STATIC inline
UINT64
MdpKickNow (
  VOID
  )
{
  UINT64  Ticks;

  __asm__ volatile ("isb; mrs %0, cntpct_el0" : "=r" (Ticks));
  return Ticks;
}

STATIC inline
VOID
MdpKickCommandModeFrame (
  VOID
  )
{
  volatile UINT64  *Last = (volatile UINT64 *)MDP_KICK_LAST_ADDR;
  UINT64           Now;
  UINTN            Ctl;
  UINTN            Base;

  Now = MdpKickNow ();
  if ((*Last != 0) && (Now >= *Last)) {
    while (MdpKickNow () - *Last < MDP_KICK_MIN_TICKS) {
    }
  }

  for (Ctl = 0; Ctl < MDP_KICK_CTL_COUNT; Ctl++) {
    Base = MDP_KICK_CTL_BASE + Ctl * MDP_KICK_CTL_STRIDE;
    if (MmioRead32 (Base + MDP_KICK_OP_MODE) & MDP_KICK_CMD_MODE) {
      MmioWrite32 (Base + MDP_KICK_START, 1);
    }
  }

  *Last = MdpKickNow ();
}

// Non-blocking variant for timer callbacks: kick only if the last kick is at
// least one frame old.
STATIC inline
BOOLEAN
MdpKickIfIdle (
  VOID
  )
{
  volatile UINT64  *Last = (volatile UINT64 *)MDP_KICK_LAST_ADDR;
  UINT64           Now   = MdpKickNow ();

  if ((*Last != 0) && (Now >= *Last) && (Now - *Last < MDP_KICK_MIN_TICKS)) {
    return FALSE;
  }

  MdpKickCommandModeFrame ();
  return TRUE;
}

#endif /* _MDP_KICK_H_ */
