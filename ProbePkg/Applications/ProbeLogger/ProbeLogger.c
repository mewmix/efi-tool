#include <Uefi.h>

#include <Guid/GlobalVariable.h>

#include <IndustryStandard/SmBios.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiApplicationEntryPoint.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#include <Protocol/LoadedImage.h>
#include <Protocol/PciIo.h>
#include <Protocol/SimpleFileSystem.h>
#include <Protocol/Smbios.h>

STATIC
EFI_STATUS
WriteLine(
  IN EFI_FILE_PROTOCOL  *File,
  IN CONST CHAR16       *Line
  )
{
  EFI_STATUS Status;
  UINTN      Size;

  if (File == NULL || Line == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  Size = StrLen(Line) * sizeof(CHAR16);
  Status = File->Write(File, &Size, (VOID *)Line);
  if (EFI_ERROR(Status)) {
    return Status;
  }

  Size = sizeof(L"\r\n") - sizeof(CHAR16);
  return File->Write(File, &Size, L"\r\n");
}

STATIC
VOID
WriteKeyValue(
  IN EFI_FILE_PROTOCOL  *File,
  IN CONST CHAR16       *Key,
  IN CONST CHAR16       *Value
  )
{
  CHAR16 Line[256];

  if (Value == NULL) {
    Value = L"";
  }

  UnicodeSPrint(Line, sizeof(Line), L"%s: %s", Key, Value);
  WriteLine(File, Line);
}

STATIC
EFI_STATUS
GetUefiVarUint8(
  IN  CONST CHAR16  *Name,
  OUT UINT8         *OutValue
  )
{
  EFI_STATUS Status;
  UINTN      Size;

  Size = sizeof(UINT8);
  Status = gRT->GetVariable((CHAR16 *)Name, &gEfiGlobalVariableGuid, NULL, &Size, OutValue);
  return Status;
}

STATIC
CHAR16 *
GetSmbiosString(
  IN SMBIOS_STRUCTURE_POINTER  *Struct,
  IN UINT8                     StringId
  )
{
  STATIC CHAR16 Buffer[128];
  CHAR8         *StringArray;
  UINT8         Index;

  Buffer[0] = L'\0';

  if (Struct == NULL || StringId == 0) {
    AsciiStrToUnicodeStrS("Unknown", Buffer, sizeof(Buffer) / sizeof(Buffer[0]));
    return Buffer;
  }

  StringArray = (CHAR8 *)((UINTN)Struct->Raw + Struct->Hdr->Length);
  for (Index = 1; Index < StringId; Index++) {
    while (*StringArray != '\0') {
      StringArray++;
    }
    StringArray++;
  }

  if (*StringArray == '\0') {
    AsciiStrToUnicodeStrS("Unknown", Buffer, sizeof(Buffer) / sizeof(Buffer[0]));
    return Buffer;
  }

  AsciiStrToUnicodeStrS(StringArray, Buffer, sizeof(Buffer) / sizeof(Buffer[0]));
  return Buffer;
}

STATIC
VOID
LogSmbiosInfo(
  IN EFI_FILE_PROTOCOL  *File
  )
{
  EFI_STATUS                Status;
  EFI_SMBIOS_PROTOCOL       *Smbios;
  EFI_SMBIOS_HANDLE         Handle;
  EFI_SMBIOS_TABLE_HEADER   *Record;
  BOOLEAN                   WroteBios;
  BOOLEAN                   WroteSystem;
  BOOLEAN                   WroteCpu;

  Status = gBS->LocateProtocol(&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios);
  if (EFI_ERROR(Status)) {
    return;
  }

  Handle = SMBIOS_HANDLE_PI_RESERVED;
  WroteBios = FALSE;
  WroteSystem = FALSE;
  WroteCpu = FALSE;

  while (!EFI_ERROR(Smbios->GetNext(Smbios, &Handle, NULL, &Record, NULL))) {
    SMBIOS_STRUCTURE_POINTER P;
    P.Hdr = Record;

    if (Record->Type == SMBIOS_TYPE_BIOS_INFORMATION && !WroteBios) {
      WriteLine(File, L"[BIOS]");
      WriteKeyValue(File, L"Vendor", GetSmbiosString(&P, P.Type0->Vendor));
      WriteKeyValue(File, L"Version", GetSmbiosString(&P, P.Type0->BiosVersion));
      WriteKeyValue(File, L"ReleaseDate", GetSmbiosString(&P, P.Type0->BiosReleaseDate));
      WroteBios = TRUE;
    } else if (Record->Type == SMBIOS_TYPE_SYSTEM_INFORMATION && !WroteSystem) {
      WriteLine(File, L"[System]");
      WriteKeyValue(File, L"Manufacturer", GetSmbiosString(&P, P.Type1->Manufacturer));
      WriteKeyValue(File, L"Product", GetSmbiosString(&P, P.Type1->ProductName));
      WriteKeyValue(File, L"Serial", GetSmbiosString(&P, P.Type1->SerialNumber));
      WroteSystem = TRUE;
    } else if (Record->Type == SMBIOS_TYPE_PROCESSOR_INFORMATION && !WroteCpu) {
      WriteLine(File, L"[CPU]");
      WriteKeyValue(File, L"Manufacturer", GetSmbiosString(&P, P.Type4->ProcessorManufacturer));
      WriteKeyValue(File, L"Version", GetSmbiosString(&P, P.Type4->ProcessorVersion));
      WroteCpu = TRUE;
    }
  }
}

STATIC
VOID
LogPciDevices(
  IN EFI_FILE_PROTOCOL  *File
  )
{
  EFI_STATUS Status;
  UINTN      HandleCount;
  EFI_HANDLE *HandleBuffer;
  UINTN      Index;

  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiPciIoProtocolGuid, NULL, &HandleCount, &HandleBuffer);
  if (EFI_ERROR(Status)) {
    return;
  }

  WriteLine(File, L"[PCI]");

  for (Index = 0; Index < HandleCount; Index++) {
    EFI_PCI_IO_PROTOCOL *PciIo;
    UINT32              PciId;
    CHAR16              Line[64];

    Status = gBS->HandleProtocol(HandleBuffer[Index], &gEfiPciIoProtocolGuid, (VOID **)&PciIo);
    if (EFI_ERROR(Status)) {
      continue;
    }

    PciId = 0;
    Status = PciIo->Pci.Read(PciIo, EfiPciIoWidthUint32, 0, 1, &PciId);
    if (EFI_ERROR(Status)) {
      continue;
    }

    UnicodeSPrint(
      Line,
      sizeof(Line),
      L"0x%04x:0x%04x",
      (UINT16)(PciId & 0xFFFF),
      (UINT16)((PciId >> 16) & 0xFFFF)
      );
    WriteLine(File, Line);
  }

  gBS->FreePool(HandleBuffer);
}

STATIC
EFI_STATUS
RunWriteTest(
  IN EFI_FILE_PROTOCOL  *Root,
  IN EFI_FILE_PROTOCOL  *LogFile
  )
{
  EFI_STATUS        Status;
  EFI_FILE_PROTOCOL *ProbeFile;
  UINT8             Data[1024];
  UINT8             ReadBuf[1024];
  UINTN             Size;

  if (Root == NULL || LogFile == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  SetMem(Data, sizeof(Data), 0xAA);

  Status = Root->Open(
    Root,
    &ProbeFile,
    L"LOGS\\PROBE.BIN",
    EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE,
    0
    );
  if (EFI_ERROR(Status)) {
    WriteLine(LogFile, L"IO_PROBE: FAIL (Open)");
    return Status;
  }

  Size = sizeof(Data);
  Status = ProbeFile->Write(ProbeFile, &Size, Data);
  if (EFI_ERROR(Status)) {
    ProbeFile->Close(ProbeFile);
    WriteLine(LogFile, L"IO_PROBE: FAIL (Write)");
    return Status;
  }

  Status = ProbeFile->Flush(ProbeFile);
  if (EFI_ERROR(Status)) {
    ProbeFile->Close(ProbeFile);
    WriteLine(LogFile, L"IO_PROBE: FAIL (Flush)");
    return Status;
  }

  Status = ProbeFile->SetPosition(ProbeFile, 0);
  if (EFI_ERROR(Status)) {
    ProbeFile->Close(ProbeFile);
    WriteLine(LogFile, L"IO_PROBE: FAIL (Seek)");
    return Status;
  }

  Size = sizeof(ReadBuf);
  Status = ProbeFile->Read(ProbeFile, &Size, ReadBuf);
  ProbeFile->Close(ProbeFile);
  if (EFI_ERROR(Status)) {
    WriteLine(LogFile, L"IO_PROBE: FAIL (Read)");
    return Status;
  }

  if (CompareMem(Data, ReadBuf, sizeof(Data)) == 0) {
    WriteLine(LogFile, L"IO_PROBE: PASS");
    return EFI_SUCCESS;
  }

  WriteLine(LogFile, L"IO_PROBE: FAIL (Data Corruption)");
  return EFI_DEVICE_ERROR;
}

EFI_STATUS
EFIAPI
UefiMain(
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                       Status;
  EFI_LOADED_IMAGE_PROTOCOL        *LoadedImage;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL  *SimpleFs;
  EFI_FILE_PROTOCOL                *Root;
  EFI_FILE_PROTOCOL                *LogFile;
  EFI_FILE_PROTOCOL                *LogDir;
  EFI_TIME                         Time;
  CHAR16                           LogPath[64];
  CHAR16                           Line[128];
  UINT8                            SecureBoot;
  UINT8                            SetupMode;
  EFI_DEVICE_PATH_PROTOCOL         *DevicePath;
  CHAR16                           *DevicePathText;

  Status = gBS->HandleProtocol(ImageHandle, &gEfiLoadedImageProtocolGuid, (VOID **)&LoadedImage);
  if (EFI_ERROR(Status)) {
    return Status;
  }

  Status = gBS->HandleProtocol(LoadedImage->DeviceHandle, &gEfiSimpleFileSystemProtocolGuid, (VOID **)&SimpleFs);
  if (EFI_ERROR(Status)) {
    return Status;
  }

  Status = SimpleFs->OpenVolume(SimpleFs, &Root);
  if (EFI_ERROR(Status)) {
    return Status;
  }

  Status = Root->Open(
    Root,
    &LogDir,
    L"LOGS",
    EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE,
    EFI_FILE_DIRECTORY
    );
  if (EFI_ERROR(Status)) {
    Root->Close(Root);
    return Status;
  }

  Status = gRT->GetTime(&Time, NULL);
  if (!EFI_ERROR(Status)) {
    UnicodeSPrint(
      LogPath,
      sizeof(LogPath),
      L"LOGS\\UEFI_%04u%02u%02u_%02u%02u%02u.TXT",
      Time.Year,
      Time.Month,
      Time.Day,
      Time.Hour,
      Time.Minute,
      Time.Second
      );
  } else {
    StrCpyS(LogPath, sizeof(LogPath) / sizeof(LogPath[0]), L"LOGS\\UEFI_LOG.TXT");
  }

  Status = Root->Open(
    Root,
    &LogFile,
    LogPath,
    EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE,
    0
    );
  if (EFI_ERROR(Status)) {
    LogDir->Close(LogDir);
    Root->Close(Root);
    return Status;
  }

  WriteLine(LogFile, L"-- HARNESS START --");

  if (!EFI_ERROR(gRT->GetTime(&Time, NULL))) {
    UnicodeSPrint(
      Line,
      sizeof(Line),
      L"Timestamp: %04u-%02u-%02u %02u:%02u:%02u",
      Time.Year,
      Time.Month,
      Time.Day,
      Time.Hour,
      Time.Minute,
      Time.Second
      );
    WriteLine(LogFile, Line);
  }

  UnicodeSPrint(Line, sizeof(Line), L"Firmware: %s %u", SystemTable->FirmwareVendor, SystemTable->FirmwareRevision);
  WriteLine(LogFile, Line);

  if (!EFI_ERROR(GetUefiVarUint8(L"SecureBoot", &SecureBoot))) {
    UnicodeSPrint(Line, sizeof(Line), L"SecureBoot: %u", SecureBoot);
  } else {
    UnicodeSPrint(Line, sizeof(Line), L"SecureBoot: NA");
  }
  WriteLine(LogFile, Line);

  if (!EFI_ERROR(GetUefiVarUint8(L"SetupMode", &SetupMode))) {
    UnicodeSPrint(Line, sizeof(Line), L"SetupMode: %u", SetupMode);
  } else {
    UnicodeSPrint(Line, sizeof(Line), L"SetupMode: NA");
  }
  WriteLine(LogFile, Line);

  LogSmbiosInfo(LogFile);
  LogPciDevices(LogFile);

  WriteLine(LogFile, L"[IO]");
  DevicePath = DevicePathFromHandle(LoadedImage->DeviceHandle);
  DevicePathText = NULL;
  if (DevicePath != NULL) {
    DevicePathText = ConvertDevicePathToText(DevicePath, TRUE, TRUE);
  }
  if (DevicePathText != NULL) {
    WriteKeyValue(LogFile, L"USB_Device_Path", DevicePathText);
    FreePool(DevicePathText);
  }

  RunWriteTest(Root, LogFile);

  WriteLine(LogFile, L"-- HARNESS END --");

  LogFile->Close(LogFile);
  LogDir->Close(LogDir);
  Root->Close(Root);

  gBS->Stall(5 * 1000 * 1000);
  gRT->ResetSystem(EfiResetCold, EFI_SUCCESS, 0, NULL);
  return EFI_SUCCESS;
}
