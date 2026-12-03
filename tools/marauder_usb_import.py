#!/usr/bin/env python3
"""Scan owned BLE advertisers on ESP32-C5 USB, then transfer SB1 frames to Flipper.

The Flipper app performs selection and save confirmation. This host tool only
transfers frames matching the explicitly provided name or on-air MAC.
"""
import argparse
import glob
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STORAGE_CLI = ROOT / 'firmware/vendor/momentum/scripts/storage.py'
FLIPPER_PATH = '/ext/apps_data/ble_scanner/marauder-import.sb1'
LINE_MAX = 638


def crc16(body: str) -> int:
    crc = 0xFFFF
    for byte in body.encode('ascii'):
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def ad_name(payload: bytes) -> str | None:
    pos = 0
    short = None
    while pos < len(payload):
        size = payload[pos]
        if not size or pos + 1 + size > len(payload):
            break
        kind = payload[pos + 1]
        if kind in (8, 9):
            value = payload[pos + 2:pos + 1 + size].decode('utf-8', 'replace')
            if kind == 9:
                return value
            short = value
        pos += size + 1
    return short


def parse_frame(line: str):
    if len(line) > LINE_MAX or not line.startswith('SB1,') or '*' not in line:
        return None
    body, sent_crc = line.rsplit('*', 1)
    if len(sent_crc) != 4 or f'{crc16(body):04X}' != sent_crc:
        return None
    fields = body.split(',')
    if len(fields) != 13 or len(fields[2]) != 12:
        return None
    try:
        flags = int(fields[1], 16)
        address = fields[2].upper()
        int(address, 16)
        address_type = int(fields[3], 16)
        sid = int(fields[4], 16)
        primary = int(fields[5], 16)
        secondary = int(fields[6], 16)
        int(fields[7], 16)
        int(fields[8], 16)
        status = int(fields[9], 16)
        original = int(fields[10], 16)
        copied = int(fields[11], 16)
        payload = bytes.fromhex(fields[12])
    except ValueError:
        return None
    if (flags > 15 or address_type > 3 or sid > 255 or primary > 255 or
            secondary > 255 or status > 2 or original > 65535 or
            copied != len(payload) or copied > 255 or original < copied or
            (original > copied and status != 2)):
        return None
    return (address, sid, flags, payload)


def main() -> int:
    try:
        import serial
    except ImportError as exc:
        raise RuntimeError('pyserial is required (python3 -m pip install pyserial)') from exc
    ap = argparse.ArgumentParser(description=__doc__)
    target = ap.add_mutually_exclusive_group(required=True)
    target.add_argument('--name', help='exact Complete Local Name in the BLE AD data')
    target.add_argument('--mac', help='on-air BLE MAC, not necessarily the phone settings MAC')
    ap.add_argument('--seconds', type=int, default=20)
    ap.add_argument('--marauder-port', default='/dev/serial/by-id/usb-1a86_USB_Serial-if00-port0')
    ap.add_argument('--flipper-port',
                    help='Flipper serial port; detected when exactly one Flipper is connected')
    args = ap.parse_args()
    if not args.flipper_port:
        ports = sorted(glob.glob('/dev/serial/by-id/usb-Flipper_Devices_Inc.*'))
        if len(ports) != 1:
            ap.error(f'found {len(ports)} Flipper serial ports; pass --flipper-port')
        args.flipper_port = ports[0]
    if not 3 <= args.seconds <= 60:
        ap.error('--seconds must be between 3 and 60')
    mac_filter = args.mac.replace(':', '').upper() if args.mac else None
    if mac_filter and (len(mac_filter) != 12 or any(c not in '0123456789ABCDEF' for c in mac_filter)):
        ap.error('--mac must contain six hexadecimal bytes')
    s = serial.Serial()
    s.port = args.marauder_port
    s.baudrate = 115200
    s.timeout = 0.25
    s.dtr = False
    s.rts = False
    s.open()
    selected = {}
    try:
        deadline = time.monotonic() + 15
        next_command = 0
        ready = False
        while time.monotonic() < deadline:
            if time.monotonic() >= next_command:
                s.write(b'sondable\n')
                next_command = time.monotonic() + 2
            if s.readline().strip() == b'SB1,READY':
                ready = True
                break
        if not ready:
            raise RuntimeError('Marauder did not answer SB1,READY')
        deadline = time.monotonic() + args.seconds
        while time.monotonic() < deadline:
            raw = s.readline()
            if not raw.startswith(b'SB1,') or b'*' not in raw:
                continue
            try:
                line = raw.decode('ascii').strip()
                parsed = parse_frame(line)
            except UnicodeError:
                continue
            if not parsed:
                continue
            address, sid, flags, payload = parsed
            if args.name is not None and ad_name(payload) != args.name:
                continue
            if mac_filter is not None and address != mac_filter:
                continue
            selected[(address, sid)] = (line, flags)
            if len(selected) > 32:
                selected.pop(next(iter(selected)))
    finally:
        s.write(b'stopscan\n')
        s.close()
    if not selected:
        raise RuntimeError('No matching BLE advertisement; transfer was not changed')
    with tempfile.NamedTemporaryFile(mode='w', encoding='ascii', suffix='.sb1') as tmp:
        for line, _ in selected.values():
            tmp.write(line + '\n')
        tmp.flush()
        cmd = [sys.executable, str(STORAGE_CLI), '-p', args.flipper_port]
        subprocess.run(cmd + ['mkdir', '/ext/apps_data/ble_scanner'],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
        subprocess.run(cmd + ['send', '-f', tmp.name, FLIPPER_PATH], check=True)
    extended = sum(not (flags & 1) for _, flags in selected.values())
    print(f'Transferred {len(selected)} owned advertiser(s), {extended} extended. Open Sonda BLE -> Marauder USB to select and save.')
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, RuntimeError, subprocess.CalledProcessError) as exc:
        print(f'marauder_usb_import: {exc}', file=sys.stderr)
        sys.exit(1)
