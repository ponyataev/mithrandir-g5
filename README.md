# Mithrandir — UEFI and Windows on ARM for the LG G5

**Mithrandir** is a [Project Silicium (Mu-Silicium)](https://github.com/Project-Silicium/Mu-Silicium)
UEFI port for the **LG G5** (`h1`: H850, H860, …), built on Qualcomm's
**MSM8996 / Snapdragon 820** — Qualcomm codename *Istari*, hence the name of the
best known of the Istari.

It is an overlay: the packages here are copied into a pinned Mu-Silicium tree
(`6b3d90b7`, "Version 4.1"); Mu-Silicium itself is not forked.

## Status

| | |
|---|---|
| Boot from LG aboot (LK) as an Android boot image | ✅ |
| SEC / DXE / BDS, Qualcomm DXEs from the phone's own XBL (UFS, clock, PMIC, buttons, …) | ✅ |
| UFS: all LUNs and GPTs readable | ✅ |
| Display: GOP 1440×2560 XRGB8888 on the command-mode LG4946 panel, in UEFI **and after ExitBootServices** | ✅ |
| ACPI for MSM8996 (MADT, GTDT, FADT, minimal DSDT) | ✅ |
| **Windows PE ARM64 (ADK 22621) boots to its console** | ✅ |
| Secondary CPUs in Windows: 3 of 4 cores (the 4th refreshes the panel) | ✅ |
| USB host / OTG: clocks, QUSB2 PHY PLL lock, DWC3 2.70a in host mode, xHCI in UEFI | ✅ |
| USB OTG VBUS (5 V) — mouse and keyboard work in WinPE | ✅ |
| Touch, GPU, Wi-Fi, audio, modem | ❌ |

Nothing in this repository is redistributable vendor code: the Qualcomm DXEs
are extracted from **your own** phone's XBL by `tools/extract-xbl.py`, and WinPE
comes from the Windows ADK.

![Split-panel debugging](docs/img/split-panel-debug.jpg)

*The photo that cracked the display: the left half (CTL0) froze when the
kicker core started, the right half (CTL1) kept going — a CTL_START issued while
PING_PONG_DONE was still pending wedges that CTL.*

## Layout

| Path | What |
|---|---|
| `Silicon/Qualcomm/IstariPkg` | MSM8996 SoC package: SEC, display, USB host, ramoops log, SPMI |
| `Platforms/LG/h1Pkg` | LG G5 platform: DSC/FDF, memory map, Qualcomm config map, DXE lists, bring-up drivers |
| `Acpi/` | MSM8996 ACPI tables (`tools/gen-acpi.py`) and DSDT |
| `Resources/` | build config (`h1.toml`) and the stub DTB aboot needs |
| `patches/` | small changes to Mu-Silicium (BootShim, page size, Mu_Basecore symbols) |
| `tools/` | XBL/FV extraction, combo boot image, WinPE BCD generator, ACPI generator |
| `scripts/` | overlay install, build, one-shot bring-up iteration |

## How it boots

1. **MSM8996 LK ignores the header kernel address**: 64-bit kernels always land
   at `0x80080000`, and the boot image page size must be 4096.
2. `tools/make-combo.py` builds one boot image that carries **TWRP and UEFI**:
   the TWRP `Image` with `code0` patched to branch to a shim; the shim jumps to
   the UEFI FD (in place at `0x81A81000`) unless a flag in LG's ramoops carve-out
   says the previous UEFI run died, in which case it boots TWRP.
3. Every UEFI log line also goes into the Linux **ramoops console zone**
   (`0xC0000000`, uncached), so after a crash or a watchdog bite TWRP shows it
   in `/sys/fs/pstore/console-ramoops`. `scripts/iterate.sh` turns this into a
   fully unattended build → flash → boot → read-log cycle.

## Display (command-mode panel)

aboot leaves VIG0/VIG1 (720×2560 each) scanning one RGB888 buffer at
`0x83401000`, CTL0/CTL1 in command mode, no ping-pong tear check. SEC switches
both pipes to XRGB8888. Command mode means nothing reaches the glass without a
`CTL_START`, so a **spare CPU core** (MPIDR `0x101`, hidden from the MADT) runs a
tiny loop (`IstariPkg/Drivers/H1DisplayRefreshDxe/AArch64/Kicker.S`) that, every
20 ms, waits for PP0/PP1 DONE (MDP `INTR_STATUS 0x901014` bits 8/9, ~12 ms per
frame), acknowledges them and kicks both CTLs. It keeps running after
ExitBootServices, which is how Windows' BasicDisplay output is visible.

## Windows PE

* `tools/make-winpe-bcd.py` builds the WinPE media BCD on Linux (libhivex): the
  ramdisk device element format was reconstructed from a real WinRE store.
* Media on a FAT32 partition: `EFI/BOOT/BOOTAA64.EFI`, `EFI/Microsoft/Boot/{BCD,
  bootmgfw.efi,Resources/bootres.dll}`, `boot/boot.sdi`, `sources/boot.wim`.
* Needed fixes: HLOS DDR ends at `0x17E4BFFFF` (the top 27 MB is a secure
  carve-out); ACTLR_EL1 / AMCNTENSET0 kernel patches.
* SMP: the GIC-500 redistributors are `0x40000` apart (VLPI frames), not
  `0x20000` — with the wrong MADT GICR addresses the board reset as soon as
  Windows started a second core. Then the KEP "GICv3 without IRM" kernel patch
  had to go: its stub assumes one core per cluster and dropped Windows'
  broadcast IPIs on the 820 (`0x0/0x1/0x100/0x101`), which hung the boot spinner.
  The GIC-500 handles IRM itself.
* Windows 11 24H2+ will never run: it needs ARMv8.1, Kryo is ARMv8.0.

## USB host — where it stands

`IstariPkg/Drivers/UsbHostDxe`: USB30 GDSC + clocks, QUSB2 init (PLL locks with
the single-ended reference), DWC3 host mode USB 2.0 only (UTMI as PIPE clock),
registered for the open `XhciDxe`. VBUS comes from the PMI8996 charger's own
OTG boost: `OTG_CFG (0x11F1)` = command control with RID detection off (the
USB-C port has no ID pin), then `OTG_EN` in `CMD_CHG (0x1242)`. A USB mouse
and keyboard work in WinPE through a plain OTG adapter, no powered hub.

The trap: SPMI Register Read/Write (opcodes 15/14) only address registers
0x00-0x1F; on PMIC addresses the arbiter acks them and drops the write.
`Msm8996SpmiLib` uses Extended Register Read/Write Long (1/0), like Linux.

## Build

```bash
python3 -m venv ../.venv && ../.venv/bin/pip install -r ../Mu-Silicium/pip-requirements.txt
XBL=/path/to/your/xbl.bin scripts/build.sh DEBUG
python3 tools/make-combo.py <your TWRP boot.img> ../Mu-Silicium/Build/h1Pkg/DEBUG_CLANGPDB/FV/SILICIUM_UEFI.fd out/combo.img
```

## ⚠ Safety

Only the `boot` partition is ever written. Do not touch `xbl`, `aboot`, `tz`,
`rpm`, `hyp`, `pmic`, `devinfo`, `modemst*`, `fsg`, `persist` — and on an
unofficially unlocked G5 above all not `raw_resources`. Keep a backup of `boot`.

## Credits

* [Project Silicium / Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium) and Microsoft Project Mu
* [midopix/uefi-g0245d](https://github.com/midopix/uefi-g0245d): the first MSM8996 Mu-Silicium overlay; the SPMI library and two Mu patches come from it
* Linux mainline (msm8996 clocks, QUSB2, DWC3, MDP5) for register knowledge
* [kupiakos/pybcd](https://github.com/kupiakos/pybcd) and [J0SH1X/bcdtools](https://github.com/J0SH1X/bcdtools) for the BCD format
* ReactOS `boot/environ` for the BCD device descriptor layout

## License

BSD-2-Clause-Patent, see [LICENSE](LICENSE).
