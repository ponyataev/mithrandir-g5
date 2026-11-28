/** @file
 *  Qualcomm UEFI configuration parameters for the LG G5 (MSM8996).
 *  Generated from [ConfigParameters] of the uefiplat.cfg inside the device XBL
 *  (string entries dropped, NumActiveCores raised from 2 to 4).
 *
 *  SPDX-License-Identifier: BSD-2-Clause-Patent
 **/

#include <Library/ConfigurationMapLib.h>

STATIC
EFI_CONFIGURATION_ENTRY_DESCRIPTOR
gConfigurationDescriptor[] = {
  {"SerialPortBufferSize", 0x8000},
  {"NumCpusFuseAddr", 0x5c04c},
  {"EnableShell", 0x1},
  {"SharedIMEMBaseAddr", 0x66bf000},
  {"MassStorageCookieAddr", 0x7b3000},
  {"MassStorageCookieOffset", 0x0},
  {"MassStorageCookieSize", 0x4},
  {"MemoryCaptureModeOffset", 0x1c},
  {"AbnormalResetOccurredOffset", 0x24},
  {"NumCpus", 0x4},
  {"NumActiveCores", 0x4},
  {"MaxLogFileSize", 0x800000},
  {"USBHS1_Config", 0x0},
  {"UsbFnIoRevNum", 0x10001},
  {"PwrBtnShutdownFlag", 0x0},
  {"Sdc1GpioConfigOn", 0x1e92},
  {"Sdc2GpioConfigOn", 0x1e92},
  {"Sdc1GpioConfigOff", 0xa00},
  {"Sdc2GpioConfigOff", 0xa00},
  {"EnableSDHCSwitch", 0x1},
  {"RpmbHalfSectorGranularity", 0x2},
  {"PSHoldOffset", 0xb000},
  {"PSHoldSHFT", 0x0},
  {"GCCResetValueAddress", 0x66bf028},
  {"PCIeRPNumber", 0x101},
  {"SecurityFlag", 0x0},
  {"HaltBootOnFuseBlown", 0x0}
};

VOID
GetConfigurationMap (
  OUT EFI_CONFIGURATION_ENTRY_DESCRIPTOR **ConfigurationDescriptor,
  OUT UINT8                               *ConfigurationDescriptorCount)
{
  *ConfigurationDescriptor      = gConfigurationDescriptor;
  *ConfigurationDescriptorCount = ARRAY_SIZE (gConfigurationDescriptor);
}
