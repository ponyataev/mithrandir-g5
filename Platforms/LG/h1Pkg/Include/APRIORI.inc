# Dispatch order for the Qualcomm MSM8996 drivers taken from the phone's own
# XBL (tools/extract-xbl.py), modelled on the MSM8998 (cheeseburger) order.
APRIORI DXE {
  INF MdeModulePkg/Core/Dxe/DxeMain.inf
  INF MdeModulePkg/Universal/PCD/Dxe/Pcd.inf

  INF Binaries/h1/QcomPkg/Drivers/EnvDxe/EnvDxe.inf

  INF MdeModulePkg/Universal/ReportStatusCodeRouter/RuntimeDxe/ReportStatusCodeRouterRuntimeDxe.inf
  INF MdeModulePkg/Universal/StatusCodeHandler/RuntimeDxe/StatusCodeHandlerRuntimeDxe.inf
  INF MdeModulePkg/Core/RuntimeDxe/RuntimeDxe.inf
  INF ArmPkg/Drivers/CpuDxe/CpuDxe.inf
  INF ArmPkg/Drivers/ArmGicDxe/ArmGicDxe.inf
  INF ArmPkg/Drivers/TimerDxe/TimerDxe.inf
  INF MdeModulePkg/Universal/WatchdogTimerDxe/WatchdogTimer.inf
  INF MdeModulePkg/Universal/SecurityStubDxe/SecurityStubDxe.inf

  INF Binaries/h1/QcomPkg/Drivers/SmemDxe/SmemDxe.inf
  INF Binaries/h1/QcomPkg/Drivers/DALSys/DALSys.inf
  INF Binaries/h1/QcomPkg/Drivers/HWIODxeDriver/HWIODxeDriver.inf
  INF Binaries/h1/QcomPkg/Drivers/ChipInfo/ChipInfo.inf
  INF Binaries/h1/QcomPkg/Drivers/PlatformInfoDxeDriver/PlatformInfoDxeDriver.inf

  INF EmbeddedPkg/MetronomeDxe/MetronomeDxe.inf

  INF Binaries/h1/QcomPkg/Drivers/GlinkDxe/GlinkDxe.inf
  INF Binaries/h1/QcomPkg/Drivers/ULogDxe/ULogDxe.inf
  INF Binaries/h1/QcomPkg/Drivers/NpaDxe/NpaDxe.inf
  INF Binaries/h1/QcomPkg/Drivers/ClockDxeDriver/ClockDxeDriver.inf

  INF MdeModulePkg/Universal/Disk/DiskIoDxe/DiskIoDxe.inf
  INF MdeModulePkg/Universal/Disk/PartitionDxe/PartitionDxe.inf

  INF Binaries/h1/QcomPkg/Drivers/SdccDxe/SdccDxe.inf
  INF Binaries/h1/QcomPkg/Drivers/UFSDxe/UFSDxe.inf

  INF MdeModulePkg/Universal/Disk/UnicodeCollation/EnglishDxe/EnglishDxe.inf
  INF FatPkg/EnhancedFatDxe/Fat.inf
  INF MdeModulePkg/Universal/Variable/RuntimeDxe/VariableRuntimeDxe.inf

  INF EmbeddedPkg/EmbeddedMonotonicCounter/EmbeddedMonotonicCounter.inf
  INF MdeModulePkg/Universal/ResetSystemRuntimeDxe/ResetSystemRuntimeDxe.inf
  INF EmbeddedPkg/RealTimeClockRuntimeDxe/RealTimeClockRuntimeDxe.inf
  INF MdeModulePkg/Universal/PrintDxe/PrintDxe.inf
  INF MdeModulePkg/Universal/DevicePathDxe/DevicePathDxe.inf
  INF MdeModulePkg/Universal/CapsuleRuntimeDxe/CapsuleRuntimeDxe.inf
  INF MdeModulePkg/Universal/HiiDatabaseDxe/HiiDatabaseDxe.inf
  INF MdeModulePkg/Universal/BdsDxe/BdsDxe.inf

  INF Binaries/h1/QcomPkg/Drivers/DALTLMM/DALTLMM.inf
  INF Binaries/h1/QcomPkg/Drivers/I2C/I2C.inf
  INF Binaries/h1/QcomPkg/Drivers/SPMI/SPMI.inf
  INF Binaries/h1/QcomPkg/Drivers/PmicDxe/PmicDxe.inf
  INF Binaries/h1/QcomPkg/Drivers/AdcDxe/AdcDxe.inf
  # (bring-up) INF Binaries/h1/QcomPkg/Drivers/UsbfnDwc3Dxe/UsbfnDwc3Dxe.inf  -- UsbConfigDxe ASSERTs: "failed to open loaded image protocol"

  INF MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbMassStorageDxe/UsbMassStorageDxe.inf

  # (bring-up) INF Binaries/h1/QcomPkg/Drivers/UsbMsdDxe/UsbMsdDxe.inf  -- UsbConfigDxe ASSERTs: "failed to open loaded image protocol"
  # (bring-up) INF Binaries/h1/QcomPkg/Drivers/UsbDeviceDxe/UsbDeviceDxe.inf  -- UsbConfigDxe ASSERTs: "failed to open loaded image protocol"
  # (bring-up) INF Binaries/h1/QcomPkg/Drivers/UsbConfigDxe/UsbConfigDxe.inf  -- UsbConfigDxe ASSERTs: "failed to open loaded image protocol"

  INF EmbeddedPkg/SimpleTextInOutSerial/SimpleTextInOutSerial.inf
  INF MdeModulePkg/Universal/Console/ConPlatformDxe/ConPlatformDxe.inf
  INF MdeModulePkg/Universal/Console/ConSplitterDxe/ConSplitterDxe.inf
  INF MdeModulePkg/Universal/Console/GraphicsConsoleDxe/GraphicsConsoleDxe.inf

  INF Binaries/h1/QcomPkg/Drivers/ButtonsDxe/ButtonsDxe.inf
  INF Binaries/h1/QcomPkg/Drivers/TsensDxe/TsensDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/h1/QcomPkg/Drivers/DisplayDxe/DisplayDxe.inf
!else
  INF SiliciumPkg/Drivers/SimpleFbDxe/SimpleFbDxe.inf
!endif

  # (bring-up) INF Binaries/h1/QcomPkg/Drivers/TzDxe/TzDxe.inf  -- ASSERT TzeLoaderDxe.c(685)
  # (bring-up) INF Binaries/h1/QcomPkg/Drivers/HashDxe/HashDxe.inf  -- needs TzDxe
  # (bring-up) INF Binaries/h1/QcomPkg/Drivers/RngDxe/RngDxe.inf  -- needs TzDxe
}
