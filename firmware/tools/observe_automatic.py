"""Observe an automatic paired update over USB without requesting an update/reset."""

import argparse
import json
from pathlib import Path
import re
import time

import serial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--s3", default="COM5")
    parser.add_argument("--c3", default="COM6")
    parser.add_argument("--version", required=True)
    parser.add_argument("--timeout", type=int, default=300)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    streams = {}
    buffers = {"s3": bytearray(), "c3": bytearray()}
    statuses = {}
    events = []
    installed = {}
    validated = {}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    end = time.monotonic() + args.timeout
    with args.output.with_suffix(".log").open("w", encoding="utf-8") as log:
        try:
            while time.monotonic() < end:
                for board, port in (("s3", args.s3), ("c3", args.c3)):
                    try:
                        if board not in streams:
                            connection = serial.Serial()
                            connection.port = port
                            connection.baudrate = 115200
                            connection.timeout = 0
                            connection.dtr = True
                            connection.rts = False
                            connection.open()
                            streams[board] = connection
                            # A status query is the only USB command this observer sends.
                            connection.write(b"status\n")
                        connection = streams[board]
                        buffers[board].extend(connection.read(connection.in_waiting))
                        while b"\n" in buffers[board]:
                            raw, _, remaining = buffers[board].partition(b"\n")
                            buffers[board] = bytearray(remaining)
                            line = raw.decode("utf-8", "replace").strip()
                            if not any(marker in line for marker in ("STATUS", "AUTO_OTA_INSTALL", "OTA_SELF_TEST", "Download", "Signed image", "ota:", "SELF_TEST", "oled:", "web:")):
                                continue
                            record = f"{time.time():.3f} {board} {line}"
                            print(record, flush=True)
                            log.write(record + "\n")
                            log.flush()
                            if "AUTO_OTA_INSTALL" in line and f"version={args.version}" in line:
                                installed[board] = time.time()
                                events.append({"board": board, "event": "automatic_install", "time": installed[board]})
                            if "OTA_SELF_TEST_PASS" in line:
                                validated[board] = time.time()
                                events.append({"board": board, "event": "trial_validated", "time": validated[board]})
                            if "STATUS board=" in line:
                                statuses[board] = line
                    except (serial.SerialException, OSError):
                        if board in streams:
                            streams.pop(board).close()
                complete = all(board in installed and board in validated and
                               f"version={args.version} " in statuses.get(board, "") and
                               "wifi=online peer=online allow_ota=yes" in statuses.get(board, "")
                               for board in ("s3", "c3"))
                if complete:
                    ordered = validated["c3"] <= installed["s3"]
                    result = {"passed": ordered, "version": args.version, "events": events,
                              "final_status": statuses, "button_presses": 0,
                              "usb_commands": ["status"], "c3_validated_before_s3_install": ordered}
                    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
                    if not ordered:
                        raise SystemExit("Update sequence validation failed")
                    print("PASS: both automatic updates validated; C3 completed before S3 installation", flush=True)
                    return
                time.sleep(0.1)
        finally:
            for connection in streams.values():
                connection.close()
    args.output.write_text(json.dumps({"passed": False, "events": events, "final_status": statuses}, indent=2) + "\n", encoding="utf-8")
    raise SystemExit("Automatic update observation timed out")


if __name__ == "__main__":
    main()
