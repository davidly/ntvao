#!/usr/bin/env python3
"""Build an Apple-1 image containing the interpreter and an Intel 8008 program."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
HOST_ENTRY = 0x0800
GUEST_BASE = 0x4000
GUEST_SIZE = 0x4000


def load_guest(path):
    image = bytearray(GUEST_SIZE)
    base = 0
    seen_data = False
    eof = False
    for line_number, line in enumerate(path.read_text(encoding='ascii').splitlines(), 1):
        line = line.strip()
        if not line:
            continue
        try:
            if eof or not line.startswith(':'):
                raise ValueError('unexpected record')
            record = bytes.fromhex(line[1:])
            if len(record) < 5 or len(record) != record[0] + 5 or sum(record) & 255:
                raise ValueError('invalid record length or checksum')
            address = int.from_bytes(record[1:3], 'big')
            kind = record[3]
            data = record[4:-1]
            if kind == 0:
                start = base + address
                end = start + len(data)
                if end > GUEST_SIZE:
                    raise ValueError('data outside guest address space $0000-$3FFF')
                image[start:end] = data
                seen_data |= bool(data)
            elif kind == 1 and not data:
                # A08 can put the final assembly address here.
                eof = True
            elif kind in (2, 4) and not address and len(data) == 2:
                base = int.from_bytes(data, 'big') << (4 if kind == 2 else 16)
            elif kind in (3, 5) and not address and len(data) == 4:
                # The command-line entry point follows the ntv8008 convention.
                continue
            else:
                raise ValueError(f'invalid or unsupported record type {kind:02X}')
        except ValueError as error:
            raise ValueError(f'{path}:{line_number}: {error}') from error
    if not eof or not seen_data:
        raise ValueError(f'{path}: expected data and end-of-file records')
    return image


def numeric(text):
    return int(text, 0)


def build_core(work, args):
    obj = work / 'interpreter.o'
    binary = work / 'interpreter.bin'
    labels = work / 'interpreter.lbl'
    subprocess.run([args.ca65, HERE/'interpreter.s', '-o', obj], check=True)
    subprocess.run([args.ld65, '-C', HERE/'apple1.cfg', obj, '-o', binary, '-Ln', labels], check=True)
    offsets = {}
    for line in labels.read_text().splitlines():
        _, address, name = line.split()
        offsets[name.lstrip('.')] = int(address, 16) - HOST_ENTRY
    core = bytearray(binary.read_bytes())
    entry = offsets['guest_entry']
    core[entry:entry+2] = args.entry.to_bytes(2, 'little')
    for name, value in (
        ('input_port', args.input_port),
        ('status_port', args.status_port),
        ('output_port', args.output_port),
    ):
        core[offsets[name]] = value
    return core


def intel_record(address, data, kind=0):
    record = bytes([len(data), address >> 8, address & 255, kind]) + data
    return ':' + (record + bytes([-sum(record) & 255])).hex().upper()


def encode_image(regions, monitor):
    lines = []
    for address, region in regions:
        for offset in range(0, len(region), 16):
            data = region[offset:offset+16]
            if monitor:
                lines.append(f'{address+offset:04X}: ' + ' '.join(f'{byte:02X}' for byte in data))
            else:
                lines.append(intel_record(address+offset, data))
    if not monitor:
        lines.append(intel_record(0, b'', kind=1))
    return '\n'.join(lines) + '\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('guest', type=Path, help='8008 Intel HEX file')
    parser.add_argument('-o', '--output', type=Path, required=True)
    parser.add_argument('--entry', type=numeric, default=0x40, help='8008 entry address (default 0x40)')
    parser.add_argument('--in', dest='input_port', type=numeric, default=2)
    parser.add_argument('--status', dest='status_port', type=numeric)
    parser.add_argument('--out', dest='output_port', type=numeric, default=10)
    parser.add_argument('--ca65', default=os.environ.get('CA65', 'ca65'))
    parser.add_argument('--ld65', default=os.environ.get('LD65', 'ld65'))
    parser.add_argument('--monitor', action='store_true', help='emit Woz Monitor deposit commands')
    args = parser.parse_args()
    if args.status_port is None:
        args.status_port = (args.input_port - 1) & 7
    if not (0 <= args.entry < GUEST_SIZE and 0 <= args.input_port < 8
            and 0 <= args.status_port < 8 and args.input_port != args.status_port
            and 8 <= args.output_port < 32):
        parser.error('invalid guest entry or port selection; input and status must differ')
    try:
        guest = load_guest(args.guest)
        with tempfile.TemporaryDirectory(prefix='apple1-8008-') as directory:
            core = build_core(Path(directory), args)
        text = encode_image(((HOST_ENTRY, core), (GUEST_BASE, guest)), args.monitor)
        with args.output.open('w', encoding='ascii', newline='\n') as output:
            output.write(text)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'{parser.prog}: {error}\n')


if __name__ == '__main__':
    main()
