// I dump the RAM-log ring (0xB0000000, 4 MB) to \mu-log.bin on every FAT
// volume at ReadyToBoot so a pre-XNU failure leaves a readable Mu-Silicium
// DEBUG log on ESP/SD. Header: [0]=magic "DBGC", [1]=next write offset,
// [2]=reserved; data ring starts at +12. Best-effort: any failure is only
// a DEBUG line, never fatal. See FrameBufferSerialPortLib.c RamLogAppend.
#include <Uefi.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Guid/FileSystemInfo.h>
#include <Protocol/SimpleFileSystem.h>

#define RAM_LOG_BASE      ((UINT8 *)(UINTN)0xB0000000)
#define RAM_LOG_MAGIC     0x43474244U  // "DBGC"

STATIC EFI_EVENT  mEvent;

STATIC
VOID
EFIAPI
DumpAtReadyToBoot (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_HANDLE                *Handles;
  UINTN                     Count;
  UINTN                     Index;
  EFI_STATUS                Status;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *Fs;

  DEBUG ((DEBUG_INFO, "RamLogDump: enter\n"));

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiSimpleFileSystemProtocolGuid,
                  NULL,
                  &Count,
                  &Handles
                  );
  if (EFI_ERROR (Status) || Count == 0) {
    DEBUG ((DEBUG_ERROR, "RamLogDump: no SimpleFileSystem handles: %r\n", Status));
    return;
  }

  DEBUG ((DEBUG_INFO, "RamLogDump: %u filesystem handle(s)\n", (UINT32)Count));

  for (Index = 0; Index < Count; Index++) {
    CHAR16  Label[64];
    UINT32  Magic;
    UINT32  Pos;

    Status = gBS->HandleProtocol (
                    Handles[Index],
                    &gEfiSimpleFileSystemProtocolGuid,
                    (VOID **)&Fs
                    );
    if (EFI_ERROR (Status)) {
      continue;
    }

    // Label the volume for the log; failure to label must not stop the dump.
    Label[0] = L'\0';
    {
      EFI_FILE_SYSTEM_INFO  *Info;
      UINTN                 InfoSize;
      EFI_FILE_PROTOCOL     *Root;

      Status = Fs->OpenVolume (Fs, &Root);
      if (!EFI_ERROR (Status)) {
        InfoSize = 0;
        Status = Root->GetInfo (Root, &gEfiFileSystemInfoGuid, &InfoSize, NULL);
        if (Status == EFI_BUFFER_TOO_SMALL) {
          Info = AllocatePool (InfoSize);
          if (Info != NULL) {
            Status = Root->GetInfo (Root, &gEfiFileSystemInfoGuid, &InfoSize, Info);
            if (!EFI_ERROR (Status) && InfoSize > SIZE_OF_EFI_FILE_SYSTEM_INFO) {
              UINTN LabelBytes = InfoSize - SIZE_OF_EFI_FILE_SYSTEM_INFO;
              if (LabelBytes > (ARRAY_SIZE (Label) - 1) * sizeof (CHAR16)) {
                LabelBytes = (ARRAY_SIZE (Label) - 1) * sizeof (CHAR16);
              }
              CopyMem (Label, Info->VolumeLabel, LabelBytes);
              Label[LabelBytes / sizeof (CHAR16)] = L'\0';
            }
            FreePool (Info);
          }
        }
        Root->Close (Root);
      }
    }

    Magic = *(UINT32 *)(RAM_LOG_BASE);
    Pos   = *(UINT32 *)(RAM_LOG_BASE + 4);
    DEBUG ((
      DEBUG_INFO,
      "RamLogDump: handle %u label %s magic %08x pos %u\n",
      (UINT32)Index, Label, Magic, Pos
      ));
    if (Magic != RAM_LOG_MAGIC) {
      DEBUG ((DEBUG_ERROR, "RamLogDump: no DBGC magic on this boot, skip\n"));
      continue;
    }

    {
      EFI_FILE_PROTOCOL  *Root;
      EFI_FILE_PROTOCOL  *File;
      UINTN              Written;

      Status = Fs->OpenVolume (Fs, &Root);
      if (EFI_ERROR (Status)) {
        DEBUG ((DEBUG_ERROR, "RamLogDump: OpenVolume failed %r\n", Status));
        continue;
      }
      Status = Root->Open (
                       Root,
                       &File,
                       L"\\mu-log.bin",
                       EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE |
                       EFI_FILE_MODE_CREATE,
                       0
                       );
      if (EFI_ERROR (Status)) {
        DEBUG ((DEBUG_ERROR, "RamLogDump: open \\mu-log.bin failed %r\n", Status));
        Root->Close (Root);
        continue;
      }
      Written = 0x400000;
      Status  = File->Write (File, &Written, RAM_LOG_BASE);
      DEBUG ((
        DEBUG_INFO,
        "RamLogDump: wrote %u bytes to %s \\mu-log.bin status %r\n",
        (UINT32)Written, Label, Status
        ));
      File->Flush (File);
      File->Close (File);
      Root->Close (Root);
    }
  }

  FreePool (Handles);
  DEBUG ((DEBUG_INFO, "RamLogDump: done\n"));
}

EFI_STATUS
EFIAPI
RamLogDumpEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  DEBUG ((DEBUG_INFO, "RamLogDump: entry\n"));

  Status = gBS->CreateEventEx (
                  EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  DumpAtReadyToBoot,
                  NULL,
                  &gEfiEventReadyToBootGuid,
                  &mEvent
                  );
  DEBUG ((DEBUG_INFO, "RamLogDump: CreateEventEx status %r\n", Status));
  return Status;
}
