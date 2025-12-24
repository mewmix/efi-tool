#!/usr/bin/env python3
import argparse
import os
import subprocess
import sys


PROFILES = {
    "P0": {
        "label": "GPT-Standard",
        "commands": [
            "sgdisk --zap-all {disk}",
            "sgdisk --new=1:0:+512M --typecode=1:ef00 {disk}",
            "mkfs.vfat -F 32 -n UEFI_PROBE {disk}1",
        ],
    },
    "P1": {
        "label": "MBR-Legacy",
        "commands": [
            "sgdisk --zap-all {disk}",
            "sgdisk --mbrtogpt {disk}",
            "sgdisk --new=1:0:+512M --typecode=1:0700 {disk}",
            "mkfs.vfat -F 32 -n UEFI_PROBE {disk}1",
        ],
    },
    "P2": {
        "label": "Tiny-FAT16MBR",
        "commands": [
            "sgdisk --zap-all {disk}",
            "sgdisk --new=1:0:+128M --typecode=1:0600 {disk}",
            "mkfs.vfat -F 16 -n UEFI_PROBE {disk}1",
        ],
    },
}


def run_command(cmd, execute):
    print(cmd)
    if not execute:
        return 0
    return subprocess.call(cmd, shell=True)


def main():
    parser = argparse.ArgumentParser(description="Prep a UEFI probe USB drive.")
    parser.add_argument("--disk", required=True, help="Disk device path, e.g. /dev/sdX")
    parser.add_argument("--profile", default="P0", choices=sorted(PROFILES.keys()))
    parser.add_argument("--deploy-tree", default="./deploy_tree", help="Path to deploy tree")
    parser.add_argument("--mount-point", default="/mnt/uefi_probe", help="Mount point")
    parser.add_argument("--execute", action="store_true", help="Run destructive commands")
    args = parser.parse_args()

    if not args.execute:
        print("Dry run only. Use --execute to apply changes.")

    profile = PROFILES[args.profile]
    print("Profile: {} ({})".format(args.profile, profile["label"]))

    for cmd in profile["commands"]:
        rc = run_command(cmd.format(disk=args.disk), args.execute)
        if rc != 0:
            return rc

    os.makedirs(args.mount_point, exist_ok=True)
    if run_command("mount {disk}1 {mnt}".format(disk=args.disk, mnt=args.mount_point), args.execute) != 0:
        return 1
    if run_command("cp -r {src}/* {mnt}/".format(src=args.deploy_tree, mnt=args.mount_point), args.execute) != 0:
        return 1
    if run_command("umount {mnt}".format(mnt=args.mount_point), args.execute) != 0:
        return 1

    print("Done.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
