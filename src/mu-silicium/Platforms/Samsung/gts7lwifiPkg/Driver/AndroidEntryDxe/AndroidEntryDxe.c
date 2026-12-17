/** @file
  AndroidEntryDxe: registers the FV-resident AndroidLoader application as a
  regular Boot#### option and appends it to BootOrder.

  This mirrors the approach UniXNUDxe uses so the entry works even when
  BdsDxe does not expose its own FV handle to MsBootOptionsLib. The option is
  appended, never prepended, so UniXNU stays the default boot entry.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiDxe.h>

#include <Guid/GlobalVariable.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiDriverEntryPoint.h>
#include <Library/UefiLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Protocol/FirmwareVolume2.h>
#include <Protocol/LoadedImage.h>

#define OPTION_ATTRIBUTES  (EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS)

STATIC CONST EFI_GUID  mAndroidLoaderFileGuid = {
  0xA7D3C5E1, 0x6B2F, 0x4E8A, { 0x9C, 0x41, 0x5F, 0x0D, 0x8B, 0x2E, 0x7A, 0x63 }
};
STATIC CONST CHAR16  mDescription[] = L"Android";

STATIC
BOOLEAN
FvHasFile (
  IN EFI_HANDLE      Handle,
  IN CONST EFI_GUID  *File
  )
{
  EFI_FIRMWARE_VOLUME2_PROTOCOL  *Fv;
  EFI_FV_FILETYPE                Type;
  EFI_FV_FILE_ATTRIBUTES         Attributes;
  UINT32                         AuthStatus;
  UINTN                          Size;

  if (EFI_ERROR (gBS->HandleProtocol (Handle, &gEfiFirmwareVolume2ProtocolGuid, (VOID **)&Fv))) {
    return FALSE;
  }

  Size = 0;
  return !EFI_ERROR (Fv->ReadFile (Fv, File, NULL, &Size, &Type, &Attributes, &AuthStatus));
}

STATIC
EFI_DEVICE_PATH_PROTOCOL *
FindApplication (
  IN EFI_HANDLE  ImageHandle
  )
{
  EFI_LOADED_IMAGE_PROTOCOL    *Loaded;
  EFI_HANDLE                   *Handles;
  UINTN                        Count;
  UINTN                        Index;
  EFI_HANDLE                   FvHandle;
  MEDIA_FW_VOL_FILEPATH_DEVICE_PATH Node;
  EFI_DEVICE_PATH_PROTOCOL     *DevicePath;

  Handles = NULL;
  Count   = 0;
  FvHandle = NULL;

  Loaded = NULL;
  if (!EFI_ERROR (gBS->HandleProtocol (ImageHandle, &gEfiLoadedImageProtocolGuid, (VOID **)&Loaded)) &&
      (Loaded != NULL) && (Loaded->DeviceHandle != NULL) &&
      FvHasFile (Loaded->DeviceHandle, &mAndroidLoaderFileGuid))
  {
    FvHandle = Loaded->DeviceHandle;
  }

  if (FvHandle == NULL) {
    if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiFirmwareVolume2ProtocolGuid, NULL, &Count, &Handles))) {
      return NULL;
    }

    for (Index = 0; Index < Count; Index++) {
      if (FvHasFile (Handles[Index], &mAndroidLoaderFileGuid)) {
        FvHandle = Handles[Index];
        break;
      }
    }

    FreePool (Handles);
  }

  if (FvHandle == NULL) {
    return NULL;
  }

  DevicePath = DevicePathFromHandle (FvHandle);
  if (DevicePath == NULL) {
    return NULL;
  }

  EfiInitializeFwVolDevicepathNode (&Node, (EFI_GUID *)&mAndroidLoaderFileGuid);
  return AppendDevicePathNode (DevicePath, (EFI_DEVICE_PATH_PROTOCOL *)&Node);
}

STATIC
VOID *
BuildLoadOption (
  IN  EFI_DEVICE_PATH_PROTOCOL  *Path,
  OUT UINTN                     *Size
  )
{
  UINTN  PathSize;
  UINT8  *Option;
  UINT8  *P;

  PathSize = GetDevicePathSize (Path);
  *Size    = sizeof (UINT32) + sizeof (UINT16) + sizeof (mDescription) + PathSize;
  Option   = AllocateZeroPool (*Size);
  if (Option == NULL) {
    return NULL;
  }

  P = Option;
  WriteUnaligned32 ((UINT32 *)P, LOAD_OPTION_ACTIVE);
  P += sizeof (UINT32);
  WriteUnaligned16 ((UINT16 *)P, (UINT16)PathSize);
  P += sizeof (UINT16);
  CopyMem (P, mDescription, sizeof (mDescription));
  P += sizeof (mDescription);
  CopyMem (P, Path, PathSize);
  return Option;
}

EFI_STATUS
EFIAPI
AndroidEntryDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                Status;
  EFI_DEVICE_PATH_PROTOCOL  *Path;
  VOID                      *Option;
  UINTN                     OptionSize;
  UINT16                    *Order;
  UINTN                     OrderSize;
  UINT16                    *NewOrder;
  UINTN                     Index;
  UINT16                    Number;
  CHAR16                    Name[sizeof ("Boot####")];
  VOID                      *Existing;
  UINTN                     ExistingSize;
  BOOLEAN                   Found;
  BOOLEAN                   InOrder;

  Path = FindApplication (ImageHandle);
  if (Path == NULL) {
    DEBUG ((DEBUG_ERROR, "AndroidEntryDxe: AndroidLoader FV file not found\n"));
    return EFI_NOT_FOUND;
  }

  Option = BuildLoadOption (Path, &OptionSize);
  FreePool (Path);
  if (Option == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Order     = NULL;
  OrderSize = 0;
  GetEfiGlobalVariable2 (EFI_BOOT_ORDER_VARIABLE_NAME, (VOID **)&Order, &OrderSize);

  Found = FALSE;
  for (Index = 0; Index < OrderSize / sizeof (UINT16) && !Found; Index++) {
    UnicodeSPrint (Name, sizeof (Name), L"Boot%04x", Order[Index]);
    if (!EFI_ERROR (GetEfiGlobalVariable2 (Name, &Existing, &ExistingSize))) {
      Found = (ExistingSize == OptionSize) && (CompareMem (Existing, Option, OptionSize) == 0);
      if (Found) {
        Number = Order[Index];
      }
      FreePool (Existing);
    }
  }

  if (!Found) {
    for (Number = 0; Number < 0xFFFF; Number++) {
      UnicodeSPrint (Name, sizeof (Name), L"Boot%04x", Number);
      if (EFI_ERROR (GetEfiGlobalVariable2 (Name, &Existing, &ExistingSize))) {
        break;
      }
      FreePool (Existing);
    }

    Status = gRT->SetVariable (Name, &gEfiGlobalVariableGuid, OPTION_ATTRIBUTES, OptionSize, Option);
    DEBUG ((DEBUG_ERROR, "AndroidEntryDxe: wrote %s: %r\n", Name, Status));
    if (EFI_ERROR (Status)) {
      FreePool (Option);
      return Status;
    }
  }

  FreePool (Option);

  InOrder = FALSE;
  for (Index = 0; Index < OrderSize / sizeof (UINT16); Index++) {
    if (Order[Index] == Number) {
      InOrder = TRUE;
      break;
    }
  }

  if (!InOrder) {
    NewOrder = AllocatePool (OrderSize + sizeof (UINT16));
    if (NewOrder == NULL) {
      if (Order != NULL) {
        FreePool (Order);
      }
      return EFI_OUT_OF_RESOURCES;
    }
    if (OrderSize > 0 && Order != NULL) {
      CopyMem (NewOrder, Order, OrderSize);
    }
    NewOrder[OrderSize / sizeof (UINT16)] = Number;
    Status = gRT->SetVariable (EFI_BOOT_ORDER_VARIABLE_NAME, &gEfiGlobalVariableGuid, OPTION_ATTRIBUTES, OrderSize + sizeof (UINT16), NewOrder);
    DEBUG ((DEBUG_ERROR, "AndroidEntryDxe: appended Boot%04x to BootOrder: %r\n", Number, Status));
    FreePool (NewOrder);
  } else {
    Status = EFI_SUCCESS;
  }

  if (Order != NULL) {
    FreePool (Order);
  }
  return Status;
}
