#!/usr/bin/env python3
"""Run the 6502 interpreter under ntvao and compare with ntv8008."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

from build import HERE, intel_record


def run(command, work):
    return subprocess.run(command, cwd=work, timeout=30, check=True,
                          stdout=subprocess.PIPE).stdout


def write_guest(path, regions):
    records = [intel_record(address, bytes(data)) for address, data in regions]
    records.append(intel_record(0, b'', kind=1))
    path.write_text('\n'.join(records) + '\n', encoding='ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ntvao', type=Path, default=HERE.parent/'ntvao')
    parser.add_argument('--ntv8008', type=Path, default=HERE.parent.parent/'ntv8008')
    args = parser.parse_args()
    host = args.ntvao.resolve()
    reference = args.ntv8008.resolve()

    with tempfile.TemporaryDirectory(prefix='apple1-8008-test-') as directory:
        work = Path(directory)
        image = work/'apple.hex'

        def check(guest, *, options=(), keyboard=None, monitor=True, expected=None):
            builder = [sys.executable, HERE/'build.py', guest, '-o', image, *options]
            apple_args = []
            if monitor:
                builder.append('--monitor')
            else:
                apple_args.append('-a:0x0800')
            run(builder, work)
            if keyboard is not None:
                apple_args.append(f'-l:{keyboard}')
            actual = run([host, '-c', '-x', '-u', *apple_args, image], work)
            assert actual.endswith(b'\n'), actual
            # ntvao appends a newline at exit, which Windows' text-mode stdout writes as \r\n.
            actual = actual[:-2] if sys.platform == 'win32' and actual.endswith(b'\r\n') else actual[:-1]
            if expected is None:
                expected = run([reference/'ntv8008', guest], work)
            assert actual == expected, (guest.name, actual, expected)
            print(f'{guest.stem}: matched')

        for app in ('hello', 'count', 'e', 'sieve', 'ttt'):
            check(reference/f'a08/{app}.hex', monitor=(app != 'hello'))

        guest = work/'address-wrap.hex'
        # JMP $FFFF masks to $3FFF. LAI there must fetch its operand at $0000.
        write_guest(guest, [(0x40, [0x44, 0xFF, 0xFF]), (0x3FFF, [0x06]),
                            (0, [ord('W'), 0x55, 0x00])])
        check(guest, expected=b'W')

        guest = work/'memory-wrap.hex'
        # H:L=$FFFF aliases guest $3FFF for both stores and loads.
        write_guest(guest, [(0x100, [0x2E, 0xFF, 0x36, 0xFF, 0x06, ord('M'),
                                   0xF8, 0x06, 0, 0xC7, 0x55, 0x00])])
        check(guest, options=('--entry', '0x100'), expected=b'M')

        guest = work/'stack-wrap.hex'
        # Eight CALLs overwrite the original PC. Eight RETs then reach $00C1.
        calls = [(address, [0x46, address+0x10, 0, 0x07])
                 for address in range(0x40, 0xC0, 0x10)]
        write_guest(guest, calls + [(0xC0, [0x07, 0x06, ord('S'), 0x55, 0x00])])
        check(guest, expected=b'S')

        guest = work/'keyboard.hex'
        # Poll status twice, consume one key, check the ready bit, and echo it.
        write_guest(guest, [(0x40, [0x47, 0x3C, 0x80, 0x48, 0x53, 0,
                                  0x47, 0x3C, 0x80, 0x48, 0x53, 0,
                                  0x49, 0x3C, 0xCB, 0x48, 0x53, 0,
                                  0x7F, 0x00])])
        keyboard = work/'keyboard.txt'
        keyboard.write_bytes(b'K')
        check(guest, options=('--in', '4', '--status', '3', '--out', '31'),
              keyboard=keyboard, expected=b'K')


if __name__ == '__main__':
    main()
