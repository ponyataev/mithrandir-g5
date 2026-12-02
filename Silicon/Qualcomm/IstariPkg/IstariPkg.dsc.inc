##
#  Qualcomm MSM8996 (Snapdragon 820/821, "Istari") common platform description.
#
#  Values from the stock MSM8996 device tree (LG H850/H860) and the Qualcomm
#  uefiplat.cfg found inside the device's own XBL.
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

[Defines]
  #
  # Timer
  #
  # Virtual timer (CNTV, INTID 27), as Linux uses on 8996: the first physical
  # timer interrupt hung the board under the Qualcomm hypervisor.
  USE_PHYSICAL_TIMER                         = 0

  #
  # KEP
  #
  HAS_ACTLR_EL1_UNIMPLEMENTED_ERRATA         = 1
  HAS_AMCNTENSET0_EL0_UNIMPLEMENTED_ERRATA   = 1
  # 0: the KEP IRM stub assumes one core per cluster (Aff1 0..7, Aff0 0) and
  # drops Windows' broadcast IPIs on MSM8996 (0x0/0x1/0x100/0x101): with more
  # than one CPU the OS hangs at the boot spinner. The GIC-500 handles IRM.
  HAS_GIC_V3_WITHOUT_IRM_FLAG_SUPPORT_ERRATA = 0
  HAS_PSCI_MEMPROTECT_FAILING_ERRATA         = 1

!include QcomPkg/QcomPkg.dsc.inc

[BuildOptions]
  # Kryo is ARMv8.0-A with the crypto extensions (no LSE atomics, no RCpc).
  *_*_AARCH64_CC_FLAGS = -march=armv8-a+crypto

[PcdsFeatureFlag]
  gIstariPkgTokenSpaceGuid.PcdMdpConvertTo32bpp|TRUE
  gIstariPkgTokenSpaceGuid.PcdMdpAutoRefresh|TRUE

[PcdsFixedAtBuild]
  #
  # ACPI
  #
  gEfiMdeModulePkgTokenSpaceGuid.PcdAcpiDefaultOemTableId|0x20363939384D534D   # "MSM8996 "
  gEfiMdeModulePkgTokenSpaceGuid.PcdAcpiDefaultOemRevision|0x8996

  #
  # CPU: 2 clusters x 2 Kryo cores (MPIDR 0x0, 0x1, 0x100, 0x101)
  #
  gArmPlatformTokenSpaceGuid.PcdCoreCount|4
  gArmPlatformTokenSpaceGuid.PcdClusterCount|2

  #
  # GIC-500 (DT: interrupt-controller@9bc0000, reg <0x9bc0000 0x10000 0x9c00000 0x100000>)
  #
  gArmTokenSpaceGuid.PcdGicDistributorBase|0x09BC0000
  gArmTokenSpaceGuid.PcdGicRedistributorsBase|0x09C00000

  #
  # Architected timer. DT: interrupts = <1 13>, <1 14>, <1 11>, <1 10> (PPIs)
  # -> GIC INTIDs = PPI + 16.
  #
  gArmTokenSpaceGuid.PcdArmArchTimerSecIntrNum|29
  gArmTokenSpaceGuid.PcdArmArchTimerIntrNum|30
  gArmTokenSpaceGuid.PcdArmArchTimerVirtIntrNum|27
  gArmTokenSpaceGuid.PcdArmArchTimerHypIntrNum|26

  # aboot does not always program CNTFRQ_EL0; DT clock-frequency = 19.2 MHz.
  gSiliciumPkgTokenSpaceGuid.PcdTimerFreqOverwrite|19200000

  #
  # SMBIOS (VOID* PCDs are bounded by SiliciumPkg.dec defaults)
  #
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosProcessorModel|"Snapdragon820"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosProcessorPartNumber|"MSM8996"

[LibraryClasses]
  #
  # SEC Libraries
  #
  PlatformSecLib|IstariPkg/Library/PlatformSecLib/PlatformSecLib.inf
  Msm8996SpmiLib|IstariPkg/Library/Msm8996SpmiLib/Msm8996SpmiLib.inf
  NonDiscoverableDeviceRegistrationLib|MdeModulePkg/Library/NonDiscoverableDeviceRegistrationLib/NonDiscoverableDeviceRegistrationLib.inf

!if $(TARGET) == DEBUG
  # Screen + Linux ramoops console (read it from TWRP: /sys/fs/pstore/console-ramoops)
  SerialPortLib|IstariPkg/Library/RamoopsFbSerialPortLib/RamoopsFbSerialPortLib.inf
!endif
