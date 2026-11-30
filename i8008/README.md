# Intel 8008 on the Apple-1

This is a native 6502 interpreter for the Intel 8008. It runs programs from
[ntv8008](https://github.com/davidly/ntv8008) on a 32 KiB Apple-1 or under
`ntvao`. The interpreter starts at Apple-1 address `$0800`, uses 38 bytes
of zero page starting at `$0040` and the normal 6502 stack, and maps
the entire guest address space `$0000–$3FFF` to Apple-1 `$4000–$7FFF`.
It uses documented NMOS 6502 instructions.

## Build and run

Install Python 3 and cc65 for the `ca65` and `ld65` tools. From the
`ntvao` repository root, with `ntv8008` alongside it, run these commands.

```sh
python3 i8008/build.py ../ntv8008/a08/hello.hex --monitor -o hello8008.hex
./ntvao -c -u -p hello8008.hex
```

The guest should print `HELLO, 8008!` and halt. Replace `hello.hex` with
`count.hex`, `e.hex`, `sieve.hex`, or `ttt.hex` in the same directory.
The default guest entry is `$0040`. Use `--entry 0x...` for another guest
entry. The host entry stays `$0800`.

To use Intel HEX for the combined image, omit `--monitor` and launch
with `ntvao -a:0x0800 -c -u hello8008.hex`. The builder takes
`--ca65` and `--ld65` or the `CA65` and `LD65` environment variables
when the cc65 tools are outside PATH. It writes the full 16 KiB guest image
so unspecified guest bytes start at zero on emulators and physical hardware.

On a physical Apple-1 with writable RAM at `$0000–$7FFF`, send the
`--monitor` output as Woz Monitor deposit commands. Use carriage returns
and pace the upload so the monitor can process each line. Then enter
`0800R`. When the guest executes HLT, the interpreter returns to Woz
Monitor. Reload the image to restore guest RAM before rerunning a program
that modifies it.

## Console and CPU behavior

The default I/O ports match `ntv8008`. INP 1 polls keyboard readiness
and returns `$80` or zero. INP 2 waits for a key and returns its code with
bit 7 set. OUT 10 writes through Woz Monitor's ECHO routine, with bit 7
stripped and LF converted to the Apple-1's carriage return. Use
`--in`, `--status`, and `--out` to change the ports. Unmapped reads return
`$FF` and unmapped writes are ignored.

The interpreter models 14-bit addressing, the eight circular PC slots,
and the 8008 carry, zero, sign, and parity flags. Invalid opcodes print
a diagnostic and return to the monitor. The console profile runs until
HLT and omits external interrupt injection and guest bus timing.

Run the differential and edge-case tests after building both host emulators.

```sh
python3 i8008/test.py
```
