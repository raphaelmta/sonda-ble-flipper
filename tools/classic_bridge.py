#!/usr/bin/env python3
"""Restricted Bluetooth Classic inventory using a Linux BR/EDR adapter.

This collector never pairs or connects. It records only explicitly allowed MACs.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import time
from pathlib import Path

MAC = re.compile(r"^[0-9A-F]{2}(?::[0-9A-F]{2}){5}$")
FOUND = re.compile(r"(?:dev_found:|Device)\s+([0-9A-F]{2}(?::[0-9A-F]{2}){5})\b", re.I)
CLASS = re.compile(r"^\s*Class:\s*(0x[0-9a-f]+)", re.I | re.M)
NAME = re.compile(r"^\s*Name:\s*(.+)$", re.M)
UUID = re.compile(r"^\s*UUID:\s*(.+)$", re.M)


class ClassicError(RuntimeError):
    pass


def allowed_mac(value: str) -> str:
    value = value.upper()
    if not MAC.fullmatch(value):
        raise argparse.ArgumentTypeError("MAC deve ter formato AA:BB:CC:DD:EE:FF")
    return value


def run(argv: list[str], timeout: int) -> str:
    try:
        result = subprocess.run(argv, capture_output=True, text=True, timeout=timeout, check=False)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise ClassicError(f"falha ao executar {argv[0]}: {exc}") from exc
    if result.returncode not in (0, 124):
        raise ClassicError(f"{argv[0]} falhou: {result.stderr.strip() or result.stdout.strip()}")
    return result.stdout


def adapter_info(index: int, runner=run) -> str:
    output = runner(["btmgmt", "--index", str(index), "info"], 5)
    if "br/edr" not in output.lower():
        raise ClassicError(f"hci{index} não anuncia suporte BR/EDR")
    return output


def parse_found(output: str, allowed: set[str]) -> set[str]:
    return {m.group(1).upper() for m in FOUND.finditer(output)
            if m.group(1).upper() in allowed}


def parse_info(address: str, output: str) -> dict:
    name = NAME.search(output)
    device_class = CLASS.search(output)
    return {
        "schema": 2,
        "type": "observation",
        "transport": "classic",
        "collector": "external-bluez",
        "source": "classic_inquiry",
        "address": address,
        "address_type": "public",
        "name": name.group(1).strip() if name else None,
        "name_source": "bluez_info" if name else None,
        "class_of_device": device_class.group(1).lower() if device_class else None,
        "service_uuids": [x.strip() for x in UUID.findall(output)],
        "paired": bool(re.search(r"^\s*Paired:\s*yes\s*$", output, re.I | re.M)),
        "confirmed": False,
    }


def collect(allowed: set[str], index: int, duration: int, runner=run) -> list[dict]:
    adapter_info(index, runner)
    output = runner(["btmgmt", "--index", str(index), "--timeout", str(duration), "find", "-b"],
                    duration + 3)
    seen = parse_found(output, allowed)
    session = {
        "schema": 2, "type": "session", "transport": "classic",
        "collector": "external-bluez", "adapter": f"hci{index}",
        "duration_ms": duration * 1000, "allowed_count": len(allowed), "found_count": len(seen),
        "timestamp_unix": int(time.time()),
    }
    observations = []
    for address in sorted(seen):
        details = runner(["bluetoothctl", "--timeout", "5", "info", address], 7)
        observations.append(parse_info(address, details))
    return [session, *observations]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--allow", type=allowed_mac, action="append", required=True,
                        help="MAC de alvo próprio autorizado; pode repetir")
    parser.add_argument("--adapter", type=int, default=0, choices=range(0, 16), metavar="0..15")
    parser.add_argument("--duration", type=int, default=10, choices=range(1, 31), metavar="1..30")
    parser.add_argument("--output", type=Path, required=True, help="arquivo JSONL local")
    args = parser.parse_args(argv)
    if args.output.exists():
        parser.error("arquivo de saída já existe")
    try:
        records = collect(set(args.allow), args.adapter, args.duration)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open("x", encoding="utf-8") as file:
            for record in records:
                file.write(json.dumps(record, ensure_ascii=True, separators=(",", ":")) + "\n")
    except (ClassicError, OSError) as exc:
        print(f"classic_bridge: {exc}", file=sys.stderr)
        return 1
    print(f"{len(records)-1} alvo(s) registrado(s) em {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
