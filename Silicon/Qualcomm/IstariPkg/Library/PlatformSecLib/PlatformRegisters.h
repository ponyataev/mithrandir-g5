#ifndef _PLATFORM_REGISTERS_H_
#define _PLATFORM_REGISTERS_H_

//
// APSS watchdog (DT qcom,wdt@9830000): WDT0_EN at +0x8
//
#define APSS_WDT_ENABLE_OFFSET  0x8

//
// MDSS / MDP5 (msm8996: MDSS 0x900000, MDP block at +0x1000)
//
#define MDSS_BASE               0x00900000
#define MDP_BASE                (MDSS_BASE + 0x1000)

#define MDP_NUM_CTL             5
#define MDP_CTL(n)              (MDP_BASE + 0x1000 + (n) * 0x200)
#define CTL_LAYER(lm)           ((lm) * 4)
#define CTL_OP_MODE             0x14
#define CTL_FLUSH               0x18
#define CTL_START               0x1C
#define CTL_OP_CMD_MODE         BIT17

#define PP_TEAR_CHECK_EN        0x00
#define PP_AUTOREFRESH_CONFIG   0x30
#define PP_AUTOREFRESH_EN       BIT31

#define SSPP_SRC0_ADDR          0x14
#define SSPP_SRC_STRIDE_A       0x24
#define SSPP_SRC_FORMAT         0x30
#define SSPP_SRC_UNPACK         0x34

// SRC_FORMAT: G/B/R/A bpc [7:0], ALPHA_EN bit 8, CPP-1 [10:9], UNPACK_COUNT-1 [13:12], TIGHT bit 17
#define SRC_FORMAT_CPP(f)       ((((f) >> 9) & 0x3) + 1)
#define SRC_FORMAT_XRGB8888     0x000236FF
// Element order in memory: byte0 = B (1), byte1 = G (0), byte2 = R (2), byte3 = X (3)
#define SRC_UNPACK_BGRX         0x03020001

#endif /* _PLATFORM_REGISTERS_H_ */
