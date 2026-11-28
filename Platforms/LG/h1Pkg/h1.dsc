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
  # Bring-up: ERROR | WARN | INFO | LOAD (ends up in ramoops for TWRP)
  gEfiMdePkgTokenSpaceGuid.PcdDebugPrintErrorLevel|0x80000046

  # Debug: keep aboot's RGB888 pipeline and kick a frame per log line
  # (32 bpp + auto-refresh did not show anything on the LG4946 yet)
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|24
!else
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|32
!endif

  #
  # Platform PEI: the XBL's uefiplat.cfg says OsTypeString = "WP"
  #
  gQcomPkgTokenSpaceGuid.PcdPlatformType|"WP"

!if $(TARGET) == DEBUG
[PcdsFeatureFlag]
  gIstariPkgTokenSpaceGuid.PcdMdpConvertTo32bpp|FALSE
  gIstariPkgTokenSpaceGuid.PcdMdpAutoRefresh|FALSE
!endif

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

  #
  # ACPI Tables
  #
  h1/AcpiTables.inf
