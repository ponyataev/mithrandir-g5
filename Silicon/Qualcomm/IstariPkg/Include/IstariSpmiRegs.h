/* SPMI PMIC arbiter v2 registers (from the G0245D msm8996 port, BSD-2-Clause-Patent) */
#ifndef _ISTARI_SPMI_REGS_H_
#define _ISTARI_SPMI_REGS_H_
#define MSM8996_SPMI_CORE_BASE            0x00400F000
#define MSM8996_SPMI_CHNLS_BASE           0x04400000
#define MSM8996_SPMI_OBSRVR_BASE          0x04C00000
#define MSM8996_SPMI_CNFG_BASE            0x00400A000
#define SPMI_CH_CMD                       0x00
#define SPMI_CH_CONFIG                    0x04
#define SPMI_CH_STATUS                    0x08
#define SPMI_CH_WDATA0                    0x10
#define SPMI_CH_WDATA1                    0x14
#define SPMI_CH_RDATA0                    0x18
#define SPMI_CH_RDATA1                    0x1C
#define SPMI_V2_CHAN_STRIDE               0x8000
#define SPMI_V2_EE_STRIDE                 0x1000
#define SPMI_REG_CHNL(chan)               (0x800 + 4 * (chan))
#define SPMI_PPID_MASK                    0xFFF
#define SPMI_MAX_PERIPHS                  256
#define SPMI_STATUS_DONE                  (1 << 0)
#define SPMI_STATUS_FAILURE               (1 << 1)
#define SPMI_STATUS_DENIED                (1 << 2)
#define SPMI_STATUS_DROPPED               (1 << 3)
#define SPMI_OP_EXT_WRITEL                0
#define SPMI_OP_EXT_READL                 1
#define SPMI_OP_EXT_WRITE                 2
#define SPMI_OP_EXT_READ                  13
#define SPMI_OP_WRITE                     14
#define SPMI_OP_READ                      15
#endif
