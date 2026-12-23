"""Physically authorize USB provisioning of a pair without logging Wi-Fi credentials."""

import argparse
import getpass
import json
from pathlib import Path
import secrets
import time

import serial
from serial.tools import list_ports


def mac(value):
    result = value.replace(":", "").lower()
    if len(result) != 12 or not all(character in "0123456789abcdef" for character in result):
        raise ValueError(f"Invalid board MAC: {value}")
    return result


def configure(port, board, payload):
    print(f"\n{board.upper()} ({port}): hold BOOT for at least 6 seconds and release. Keep RESET released.")
    input("Press Enter when the button is released: ")
    connection = serial.Serial()
    connection.port = port
    connection.baudrate = 115200
    connection.timeout = 0.5
    connection.dtr = True
    connection.rts = False
    with connection:
        connection.reset_input_buffer()
        connection.write(b"status\n")
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            line = connection.readline().decode("utf-8", "replace")
            if f"board={board} " in line and "provision=open" in line:
                break
        else:
            raise RuntimeError(f"{board}: physical provisioning window not open or wrong board")
        connection.write(json.dumps(payload, separators=(",", ":")).encode("utf-8") + b"\n")
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            line = connection.readline().decode("utf-8", "replace")
            if "CONFIG_SAVED" in line:
                print(f"{board.upper()} configuration saved; restarting.")
                return
            if "CONFIG_REJECTED" in line:
                break
        raise RuntimeError(f"{board}: configuration not accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--s3", required=True)
    parser.add_argument("--c3", required=True)
    parser.add_argument("--base-url", required=True)
    parser.add_argument("--ca", type=Path)
    parser.add_argument("--disable-ota", action="store_true")
    args = parser.parse_args()
    ports = {entry.device: entry for entry in list_ports.comports()}
    board_ports = {"s3": args.s3, "c3": args.c3}
    if len(set(board_ports.values())) != 2 or not all(port in ports for port in board_ports.values()):
        parser.error("Both distinct board ports must be connected")
    macs = {board: mac(ports[port].serial_number or "") for board, port in board_ports.items()}
    if macs["s3"] == macs["c3"]:
        parser.error("Board MAC addresses must be distinct")
    if not args.base_url.startswith("https://"):
        parser.error("An HTTPS base URL is required")

    ssid = input("2.4 GHz Wi-Fi SSID: ")
    password = getpass.getpass("Wi-Fi password (hidden): ")
    if not 1 <= len(ssid.encode()) <= 32 or not 8 <= len(password.encode()) <= 63:
        parser.error("SSID must have 1–32 bytes and WPA2 passphrase 8–63 bytes")
    ca = args.ca.read_text(encoding="ascii") if args.ca else ""
    pmk, lmk = secrets.token_hex(16), secrets.token_hex(16)
    for board, other in [("s3", "c3"), ("c3", "s3")]:
        payload = {
            "action": "provision", "ssid": ssid, "password": password,
            "url": f"{args.base_url.rstrip('/')}/{board}.bin", "ca": ca,
            "peer": macs[other], "pmk": pmk, "lmk": lmk,
            "allow_ota": not args.disable_ota, "time": int(time.time()),
        }
        configure(board_ports[board], board, payload)
    print("Pair provisioned. Wi-Fi credentials, link keys and the signing key were not printed or saved by this script.")


if __name__ == "__main__":
    main()
