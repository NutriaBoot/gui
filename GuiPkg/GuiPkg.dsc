## @file
#  Standalone build of GuiPkg: the library, fonts and the sample application.
#  -D GUI_FONT=LATIN_JA selects the font set with the Japanese subset.
#  -D GUI_TEST=TRUE logs widget layout to the debug port (QEMU tests).
#
#  Copyright (c) 2026, edk2-gui contributors.
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

[Defines]
  PLATFORM_NAME           = GuiPkg
  PLATFORM_GUID           = 5f8c2e71-a49d-4b03-86e1-c79d0b2f4a16
  PLATFORM_VERSION        = 0.1
  DSC_SPECIFICATION       = 0x0001001C
  OUTPUT_DIRECTORY        = Build/GuiPkg
  SUPPORTED_ARCHITECTURES = IA32|X64|AARCH64
  BUILD_TARGETS           = DEBUG|RELEASE|NOOPT
  SKUID_IDENTIFIER        = DEFAULT
  DEFINE GUI_FONT         = LATIN
  DEFINE GUI_TEST         = FALSE
  DEFINE GUI_ROTATION     = 0

!include MdePkg/MdeLibs.dsc.inc

[LibraryClasses]
  GuiLib|GuiPkg/Library/GuiLib/GuiLib.inf
!if $(GUI_FONT) == LATIN_JA
  GuiFontLib|GuiPkg/Library/GuiFontLib/GuiFontLibLatinJa.inf
!else
  GuiFontLib|GuiPkg/Library/GuiFontLib/GuiFontLibLatin.inf
!endif
  UefiApplicationEntryPoint|MdePkg/Library/UefiApplicationEntryPoint/UefiApplicationEntryPoint.inf
  UefiBootServicesTableLib|MdePkg/Library/UefiBootServicesTableLib/UefiBootServicesTableLib.inf
  UefiRuntimeServicesTableLib|MdePkg/Library/UefiRuntimeServicesTableLib/UefiRuntimeServicesTableLib.inf
  UefiLib|MdePkg/Library/UefiLib/UefiLib.inf
  BaseLib|MdePkg/Library/BaseLib/BaseLib.inf
  BaseMemoryLib|MdePkg/Library/BaseMemoryLib/BaseMemoryLib.inf
  MemoryAllocationLib|MdePkg/Library/UefiMemoryAllocationLib/UefiMemoryAllocationLib.inf
  PrintLib|MdePkg/Library/BasePrintLib/BasePrintLib.inf
  PcdLib|MdePkg/Library/BasePcdLibNull/BasePcdLibNull.inf
  DevicePathLib|MdePkg/Library/UefiDevicePathLib/UefiDevicePathLib.inf
  DebugPrintErrorLevelLib|MdePkg/Library/BaseDebugPrintErrorLevelLib/BaseDebugPrintErrorLevelLib.inf
!if $(GUI_TEST) == TRUE
  DebugLib|OvmfPkg/Library/PlatformDebugLibIoPort/PlatformDebugLibIoPort.inf
  IoLib|MdePkg/Library/BaseIoLibIntrinsic/BaseIoLibIntrinsic.inf
  MemDebugLogLib|OvmfPkg/Library/MemDebugLogLib/MemDebugLogLibNull.inf
!else
  DebugLib|MdePkg/Library/BaseDebugLibNull/BaseDebugLibNull.inf
!endif

[PcdsFixedAtBuild]
  gGuiPkgTokenSpaceGuid.PcdGuiRotation|$(GUI_ROTATION)
!if $(GUI_TEST) == TRUE
  gGuiPkgTokenSpaceGuid.PcdGuiLayoutLog|TRUE
  gEfiMdePkgTokenSpaceGuid.PcdDebugPropertyMask|0x2F
  gEfiMdePkgTokenSpaceGuid.PcdDebugPrintErrorLevel|0x80000000
!endif

[Components]
  GuiPkg/Library/GuiLib/GuiLib.inf
  GuiPkg/Application/GuiSample/GuiSample.inf

[BuildOptions]
  *_*_*_CC_FLAGS = -DDISABLE_NEW_DEPRECATED_INTERFACES
