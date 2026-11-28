##
#  LG G5 (h1: H850, H860, H830, ...), Qualcomm MSM8996.
#
#  Copyright (c) 2011 - 2022, ARM Limited. All rights reserved.
#  Copyright (c) Microsoft Corporation.
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

[Defines]
  PLATFORM_NAME                  = h1
  PLATFORM_GUID                  = 4C9A1E62-7B3D-4F08-A5D1-8E2C60B97F14
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x00010005
  OUTPUT_DIRECTORY               = Build/h1Pkg
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = RELEASE|DEBUG
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = h1Pkg/h1.fdf
  # 0 = keep aboot's display pipeline (SimpleFbDxe, 32 bpp fix-up in SEC)
  # 1 = Qualcomm DisplayDxe from XBL (does not know LG's panel: blank screen)
  USE_CUSTOM_DISPLAY_DRIVER      = 0

!include IstariPkg/IstariPkg.dsc.inc

[PcdsFixedAtBuild]
  #
  # DDR Memory
  #
  gArmTokenSpaceGuid.PcdSystemMemoryBase|0x80000000

  #
  # UEFI Stack (must match "UEFI Stack" in MemoryMapLib)
  #
  gArmPlatformTokenSpaceGuid.PcdCPUCoresStackBase|0x92490000
  gArmPlatformTokenSpaceGuid.PcdCPUCorePrimaryStackSize|0x40000

  #
  # SMBIOS
  #
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemManufacturer|"LG"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemModel|"G5"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailModel|"h1"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailSku|"LG-H860"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemBoardModel|"h1"

  #
  # Simple Frame Buffer: LG4946, 1440x2560, converted to XRGB8888 in SEC
  #
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferWidth|1440
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferHeight|2560
!if $(TARGET) == DEBUG
  # Bring-up: ERROR | WARN | LOAD (INFO = 0x40 is too slow on screen)
  gEfiMdePkgTokenSpaceGuid.PcdDebugPrintErrorLevel|0x80000006

!endif

  # SEC converts aboot's VIG0/VIG1 pipes from RGB888 to XRGB8888 (BGRX in
  # memory); H1DisplayRefreshDxe pushes frames to the command-mode panel.
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|32

  #
  # Platform PEI: the XBL's uefiplat.cfg says OsTypeString = "WP"
  #
  gQcomPkgTokenSpaceGuid.PcdPlatformType|"WP"

[PcdsFeatureFlag]
  gIstariPkgTokenSpaceGuid.PcdMdpConvertTo32bpp|TRUE
  # aboot does not set up ping-pong tear check on this panel: no auto-refresh
  gIstariPkgTokenSpaceGuid.PcdMdpAutoRefresh|FALSE

[LibraryClasses]
  #
  # Memory Libraries
  #
  MemoryMapLib|h1Pkg/Library/MemoryMapLib/MemoryMapLib.inf

  #
  # QCOM Libraries
  #
  ConfigurationMapLib|h1Pkg/Library/ConfigurationMapLib/ConfigurationMapLib.inf

[Components]
  h1Pkg/Drivers/BringupMarkerDxe/BringupMarkerDxe.inf
  h1Pkg/Drivers/ResetTrapDxe/ResetTrapDxe.inf
  IstariPkg/Drivers/H1DisplayRefreshDxe/H1DisplayRefreshDxe.inf
  IstariPkg/Drivers/UsbHostDxe/UsbHostDxe.inf
  MdeModulePkg/Bus/Pci/NonDiscoverablePciDeviceDxe/NonDiscoverablePciDeviceDxe.inf
  MdeModulePkg/Bus/Pci/XhciDxe/XhciDxe.inf

  #
  # ACPI Tables
  #
  h1/AcpiTables.inf
