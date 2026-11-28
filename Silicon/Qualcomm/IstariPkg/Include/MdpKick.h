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
#define MDP_KICK_MIN_TICKS    (20 * 19200)   // 20 ms between kicks (a frame takes ~12 ms)
#define MDP_AUTOREFRESH_FLAG  0xC00FF208UL
#define MDP_INTR_EN           0x00901010UL   // mainline mdp5: MDP + 0x10
#define MDP_INTR_STATUS       0x00901014UL
#define MDP_INTR_CLEAR        0x00901018UL
#define MDP_PP01_DONE         0x300          // PING_PONG_0_DONE | PING_PONG_1_DONE   // != 0: hardware auto-refresh is on, never kick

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

  if (*(volatile UINT64 *)MDP_AUTOREFRESH_FLAG != 0) {
    return;   // the ping-pongs refresh the panel on their own
  }

  Now = MdpKickNow ();
  if ((*Last != 0) && (Now >= *Last)) {
    while (MdpKickNow () - *Last < MDP_KICK_MIN_TICKS) {
    }

    // Previous frame done on both ping-pongs (~12 ms), or give up after 100 ms
    while (((MmioRead32 (MDP_INTR_STATUS) & MDP_PP01_DONE) != MDP_PP01_DONE) &&
           (MdpKickNow () - *Last < 100 * 19200)) {
    }
  }

  // A START while PP_DONE is still pending wedges the CTL: acknowledge first
  MmioWrite32 (MDP_INTR_CLEAR, MDP_PP01_DONE);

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

//
// Hardware auto-refresh for the command-mode panel, so the picture keeps
// updating after ExitBootServices (Windows BasicDisplay writes the GOP buffer
// and never kicks the MDP). aboot left the ping-pongs unconfigured (no tear
// check), so the tear check runs from the internal vsync counter instead of
// the panel's TE pin. Offsets: stock DT qcom,mdss-pingpong-off (MDSS-relative);
// fields after the downstream mdss_mdp_intf_cmd.c tear-check setup.
//
#define MDP_PP_BASE(n)              (0x00900000UL + ((n) == 0 ? 0x71000 : 0x71800))
#define PP_TEAR_CHECK_EN            0x00
#define PP_SYNC_CONFIG_VSYNC        0x04
#define PP_SYNC_CONFIG_HEIGHT       0x08
#define PP_SYNC_WRCOUNT             0x0C
#define PP_VSYNC_INIT_VAL           0x10
#define PP_SYNC_THRESH              0x18
#define PP_START_POS                0x1C
#define PP_RD_PTR_IRQ               0x20
#define PP_AUTOREFRESH_CONFIG       0x30

STATIC inline
VOID
MdpEnableAutoRefresh (
  IN UINT32  Lines,
  IN UINT32  Fps
  )
{
  UINT32  VclksPerLine = 19200000 / (Fps * Lines);
  UINTN   Pp;
  UINTN   Base;

  for (Pp = 0; Pp < 2; Pp++) {   // PP0 / PP1: LM0 / LM1, one per half of the split panel
    Base = MDP_PP_BASE (Pp);
    MmioWrite32 (Base + PP_TEAR_CHECK_EN, 0);
    MmioWrite32 (Base + PP_SYNC_CONFIG_VSYNC, BIT19 | VclksPerLine);   // internal counter, no TE pin
    MmioWrite32 (Base + PP_SYNC_CONFIG_HEIGHT, 0xFFF0);
    MmioWrite32 (Base + PP_VSYNC_INIT_VAL, Lines);
    MmioWrite32 (Base + PP_RD_PTR_IRQ, Lines + 1);
    MmioWrite32 (Base + PP_START_POS, Lines);
    MmioWrite32 (Base + PP_SYNC_THRESH, (4 << 16) | 4);
    MmioWrite32 (Base + PP_SYNC_WRCOUNT, 0);
    MmioWrite32 (Base + PP_TEAR_CHECK_EN, 1);
    MmioWrite32 (Base + PP_AUTOREFRESH_CONFIG, BIT31 | 1);   // re-trigger every frame
  }

  // One START arms the auto-refresh state machine on both CTLs.
  MdpKickCommandModeFrame ();
  *(volatile UINT64 *)MDP_AUTOREFRESH_FLAG = 1;
}

#endif /* _MDP_KICK_H_ */
