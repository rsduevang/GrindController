"""Sign firmware locally and create board-specific USB and OTA images."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

BOARDS = {"s3": (9, 0x700000, "16MB"), "c3": (5, 0x1E0000, "4MB")}


def run(module, *args):
    subprocess.run([sys.executable, "-m", module, *map(str, args)], check=True)


def verify_header(image, chip, version):
    data = image.read_bytes()
    if len(data) < 112 or data[0] != 0xE9 or struct.unpack_from("<H", data, 12)[0] != chip:
        raise ValueError(f"Wrong chip or malformed build: {image}")
    if struct.unpack_from("<I", data, 32)[0] != 0xABCD5432:
        raise ValueError(f"Missing app description: {image}")
    reported_version = data[48:80].split(b"\0", 1)[0].decode("ascii")
    project = data[80:112].split(b"\0", 1)[0].decode("ascii")
    if reported_version != version or project != "GrindController":
        raise ValueError(f"Build version/project mismatch: {reported_version}, {project}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--key", type=Path, required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--build-root", type=Path, default=Path(".pio/build"))
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--board", choices=tuple(BOARDS), action="append")
    args = parser.parse_args()
    if not re.fullmatch(r"(?:0|[1-9][0-9]{0,5})(?:\.(?:0|[1-9][0-9]{0,5})){2}", args.version):
        parser.error("Version must have three numeric components")
    args.output.mkdir(parents=True, exist_ok=True)
    public = args.output / "signing-public.pem"
    run("espsecure", "extract_public_key", "--version", 2, "--keyfile", args.key, public)
    manifest = {"version": args.version, "protocol": 2, "signing_key_sha256": hashlib.sha256(public.read_bytes()).hexdigest(), "images": {}}
    otadata = args.output / "otadata-erased.bin"
    otadata.write_bytes(b"\xff" * 0x2000)
    for board in args.board or BOARDS:
        chip, slot_size, flash_size = BOARDS[board]
        build = args.build_root / board
        app = build / "firmware.bin"
        verify_header(app, chip, args.version)
        signed = args.output / f"{board}.bin"
        run("espsecure", "sign_data", "--version", 2, "--keyfile", args.key, "--output", signed, app)
        run("espsecure", "verify_signature", "--version", 2, "--keyfile", public, signed)
        size = signed.stat().st_size
        if size > slot_size:
            raise ValueError(f"Signed {board} image exceeds OTA slot: {size} > {slot_size}")
        usb = args.output / f"{board}-usb.bin"
        run("esptool", "--chip", f"esp32{board}", "merge_bin", "--flash_size", flash_size,
            "--output", usb, "0x0", build / "bootloader.bin", "0x8000", build / "partitions.bin",
            "0xe000", otadata, "0x20000", signed)
        manifest["images"][board] = {
            "version": args.version, "file": signed.name, "sha256": hashlib.sha256(signed.read_bytes()).hexdigest(),
            "bytes": size, "slot_bytes": slot_size,
            "usb_file": usb.name, "usb_sha256": hashlib.sha256(usb.read_bytes()).hexdigest(),
        }
    (args.output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
