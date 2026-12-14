##
#  Copyright (c) 2011 - 2022, ARM Limited. All rights reserved.
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

################################################################################
# Defines Section - statements that will be processed to create a Makefile.
################################################################################
[Defines]
  PLATFORM_NAME                  = gts7lwifi
  PLATFORM_GUID                  = AEE4F56A-814B-4282-B618-8A034D02B2A1
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x00010005
  OUTPUT_DIRECTORY               = Build/gts7lwifiPkg
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = RELEASE|DEBUG
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = gts7lwifiPkg/gts7lwifi.fdf
  USE_CUSTOM_DISPLAY_DRIVER      = 0

  #
  # 0 = SM8250
  # 1 = SM8250-AB
  # 2 = SM8250-AC
  #
  SOC_TYPE                       = 2

!include KonaPkg/KonaPkg.dsc.inc

[PcdsFixedAtBuild]
  #
  # DDR Memory
  #
  gArmTokenSpaceGuid.PcdSystemMemoryBase|0x80000000

  #
  # UEFI Stack
  #
  gArmPlatformTokenSpaceGuid.PcdCPUCoresStackBase|0x9FF90000
  gArmPlatformTokenSpaceGuid.PcdCPUCorePrimaryStackSize|0x40000

  #
  # SMBIOS
  #
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemManufacturer|"Samsung"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemModel|"Galaxy Tab S7 Wi-Fi"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailModel|"gts7lwifi"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailSku|"SM-T870"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemBoardModel|"Galaxy Tab S7 Wi-Fi"

  #
  # Simple Frame Buffer
  #
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferWidth|1600
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferHeight|2560
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|32

  #
  # Debug: print ASSERTs and continue instead of deadloop (enuma §0.2, 0x0F->0x0E).
  # The default 0x2F makes ASSERT handlers hang silently; 0x0E prints and continues.
  #
  gEfiMdePkgTokenSpaceGuid.PcdDebugPropertyMask|0x0000000E

  #
  # I set the UniXNU log level to DEBUG_INIT (0x01) for the diagnostic build:
  # the DEC default is DEBUG_INFO (0x40), and PcdDebugPrintErrorLevel
  # (0x8007EE0F) does not carry the INFO bit, so every UniXNULog line was
  # filtered out of the DBGC ring. INIT is enabled, so the lines reach
  # mu-log.bin where I can read them after a boot.
  #
  gUniXNUPkgTokenSpaceGuid.PcdUniXNUDebugLevel|0x00000001

  #
  # Platform PEI
  #
  gQcomPkgTokenSpaceGuid.PcdPlatformType|"LA"

[LibraryClasses]
  #
  # Memory Libraries
  #
  MemoryMapLib|gts7lwifiPkg/Library/MemoryMapLib/MemoryMapLib.inf

  #
  # QCOM Libraries
  #
  ConfigurationMapLib|gts7lwifiPkg/Library/ConfigurationMapLib/ConfigurationMapLib.inf

  #
  # UniXNU Libraries (required by UniXNU.efi / UniXNUDxe. Platform DSCs
  # map it themselves; see UniXNUPkg.dsc)
  #
  UniXNULib|UniXNUPkg/Library/UniXNULib/UniXNULib.inf
  FdtLib|MdePkg/Library/BaseFdtLib/BaseFdtLib.inf
  HobLib|MdePkg/Library/DxeHobLib/DxeHobLib.inf
  PcdLib|MdePkg/Library/BasePcdLibNull/BasePcdLibNull.inf

[Components]
  #
  # UniXNU / DarwinBoot integration (UEFI firmware guide)
  #
  UniXNUPkg/Application/UniXNU/UniXNU.inf
  UniXNUPkg/Driver/UniXNUDxe/UniXNUDxe.inf
  UniXNUPkg/Driver/UniXNURamDiskDxe/UniXNURamDiskDxe.inf
  DarwinBootPkg/Driver/DarwinBoot.inf
  gts7lwifiPkg/Driver/RamLogDumpDxe/RamLogDumpDxe.inf
