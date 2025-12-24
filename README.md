# UEFI Probe Logger

This repo contains a minimal EDK2 package (`ProbePkg`) that logs firmware, SMBIOS,
PCI IDs, and a write/verify probe to a USB device. It also includes a host-side
formatter script to prep drives in batch.

## Layout

- `ProbePkg/` EDK2 package with `ProbeLogger` UEFI application
- `host/formatter.py` host-side formatter (Linux example)

## Quick Start (EDK2 on Windows)

1. Install prerequisites:
   - Visual Studio (Desktop development with C++)
   - Python 3
   - Git

2. Run the setup script (see `setup_edk2.ps1`):
   - It clones EDK2, initializes submodules, and adds `ProbePkg`.

3. Build with the helper script (recommended):

```powershell
build_probe.cmd
```

4. Or build manually from a "Developer Command Prompt" for Visual Studio:

```powershell
cd edk2
edksetup.bat Rebuild
build -p ProbePkg/ProbePkg.dsc -a X64 -b RELEASE
```

5. Output binary:

```
edk2\Build\ProbePkg\RELEASE_VS2019\X64\ProbeLogger.efi
```

## Deployment Tree

UEFI expects a default boot path:

```
deploy_tree\
  EFI\
    BOOT\
      BOOTX64.EFI
      BOOTIA32.EFI
```

Copy the built `ProbeLogger.efi` to `BOOTX64.EFI` (and IA32 if needed).

## What Gets Logged

The app writes a timestamped file in `LOGS\`:

```
-- HARNESS START --
Timestamp: 2025-12-23 15:30:00
Firmware: American Megatrends 5.17
SecureBoot: 0
SetupMode: 1
[BIOS]
Vendor: ...
Version: ...
ReleaseDate: ...
[System]
Manufacturer: ...
Product: ...
Serial: ...
[CPU]
Manufacturer: ...
Version: ...
[PCI]
0x8086:0x06ed
0x8086:0x09b6
[IO]
USB_Device_Path: ...
IO_PROBE: PASS
-- HARNESS END --
```

## Host-Side Formatter (Linux)

Dry run:

```bash
python3 host/formatter.py --disk /dev/sdX --profile P0
```

Execute (destructive):

```bash
python3 host/formatter.py --disk /dev/sdX --profile P0 --execute
```

## Notes

- `ProbeLogger` sleeps 5 seconds, then cold-resets the machine.
- If your USB stack is slow, increase the stall delay in `ProbeLogger.c`.

## Tested

- Built with VS 2022 on Windows; UEFI app runs and logs to USB as expected.
