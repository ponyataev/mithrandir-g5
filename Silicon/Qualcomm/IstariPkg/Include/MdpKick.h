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

STATIC inline
VOID
MdpKickCommandModeFrame (
  VOID
  )
{
  UINTN  Ctl;
  UINTN  Base;

  for (Ctl = 0; Ctl < MDP_KICK_CTL_COUNT; Ctl++) {
    Base = MDP_KICK_CTL_BASE + Ctl * MDP_KICK_CTL_STRIDE;
    if (MmioRead32 (Base + MDP_KICK_OP_MODE) & MDP_KICK_CMD_MODE) {
      MmioWrite32 (Base + MDP_KICK_START, 1);
    }
  }
}

#endif /* _MDP_KICK_H_ */
