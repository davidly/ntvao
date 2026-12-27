"""Quick smoke test for ntvao. Assumes ntvao has been built in the repo root.

    python3 tests/smoke.py            # run everything (well under a minute)
    python3 tests/smoke.py -k basic   # only checks whose name contains basic
    python3 tests/smoke.py --update   # rewrite the baselines after an intended change

Checks (they run at the same time; results print in this order):
  functest  Klaus Dormann's 6502 functional test (both copies in the repo) must print S
  decimal   NMOS 6502 decimal ADC and SBC results and status flags
  programs  the sample .hex programs in the repo root, output compared to baselines
  basic     Apple 1 BASIC running ttta1.bas (one iteration), sieve.bas and e.bas
  cycles    branch and indexed instruction timing with a C++ compiler
  disasm    the 6502 disassembler against a golden listing, when a C++ compiler is available
  aztec     build lee.lib and the ttt, sieve and e samples with Aztec C (aztec/), running its MS-DOS
            tools in ntvdm, convert them with a1hex and run them; needs ntvdm beside this repository
            (or NTVDM) and a C++ compiler for a1hex
  i8008     i8008/test.py: the 8008 interpreter against ntv8008; needs cc65's ca65 and ld65 and a
            built ntv8008 beside this repository (or NTV8008, its folder)
            aztec and i8008 are skipped when what they need is missing.

More thorough: tp.hex (about 15 seconds of BASIC), ttta1.bas for all 10 iterations.
"""
import argparse
import concurrent.futures
import gzip
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / 'tests'
BASE = TESTS / 'smoke_baseline'
WINDOWS = os.name == 'nt'
EXE = '.exe' if WINDOWS else ''
EMU = Path(os.environ.get('NTVAO', ROOT / ('ntvao' + EXE))).resolve()
NTVDM = Path(os.environ.get('NTVDM', ROOT.parent / 'ntvdm' / ('ntvdm' + EXE))).resolve()
NTV8008 = Path(os.environ.get('NTV8008', ROOT.parent / 'ntv8008')).resolve()


class Failure(Exception):
    pass


def run(command, cwd, timeout=120):
    r = subprocess.run([str(c) for c in command], cwd=cwd, stdin=subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
    return r.returncode, r.stdout.decode('latin-1').replace('\r\n', '\n')


def ntvao(args, cwd, timeout=120):
    return run([EMU, '-c', *args], cwd, timeout)


def stable(text):
    text = re.sub(r'[\x00-\x08\x0b-\x1f\x7f]', '', text.replace('\r', '\n'))
    return '\n'.join(line.rstrip() for line in text.split('\n')).strip() + '\n'


def baseline(name, text, update):
    path = BASE / (name + '.txt')
    if update or not path.exists():
        BASE.mkdir(exist_ok=True)
        with open(path, 'w', encoding='latin-1', newline='\n') as f:
            f.write(text)
        return 'baseline written'
    # A checkout with core.autocrlf, as on GitHub's Windows runners, gives the baselines \r\n.
    with open(path, encoding='latin-1', newline='') as f:
        want = f.read().replace('\r\n', '\n')
    if want != text:
        w, g = want.split('\n'), text.split('\n')
        for i, (a, b) in enumerate(zip(w + [''] * len(g), g + [''] * len(w))):
            if a != b:
                raise Failure('%s differs from %s at line %d:\n      want: %r\n      got:  %r' %
                              (name, path.relative_to(ROOT), i + 1, a, b))
    return None


def compiler():
    cxx = os.environ.get('CXX') or shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
    if not cxx and WINDOWS:
        clang = Path(os.environ.get('ProgramFiles', r'C:\Program Files')) / 'LLVM/bin/clang++.exe'
        if clang.is_file():
            return str(clang)
    return cxx


def build_cxx(source_text, work, name, extra=()):
    cxx = compiler()
    (work / (name + '.cxx')).write_text(source_text)
    exe = work / (name + EXE)
    r = subprocess.run([cxx, '-std=c++17', '-O1', '-I', str(ROOT), *extra, str(work / (name + '.cxx')), '-o', str(exe)],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode != 0:
        raise Failure('%s did not compile:\n%s' % (name, r.stdout.decode(errors='replace')[-1500:]))
    return exe


# ---------------------------------------------------------------- checks

FUNCTEST = ['6502_functional_test.hex', 'functest/6502_functional_test.hex']


def check_functest(update, work):
    for hexfile in FUNCTEST:
        # It prints S and exits on success; on failure it loops at the failing test until the timeout.
        try:
            rc, out = ntvao(['-a:400', '-h', ROOT / hexfile], work, timeout=60)
        except subprocess.TimeoutExpired:
            raise Failure('%s did not finish: it loops at a failing test' % hexfile)
        if rc != 0 or out.strip() != 'S':
            raise Failure('%s exited with %d:\n%s' % (hexfile, rc, out[-500:]))
    return '%d copies passed' % len(FUNCTEST)


def check_decimal(update, work):
    # A, operand, carry in, expected A, expected NV--D-ZC. Include non-BCD digits.
    adc = [(0x00, 0x00, 0, 0x00, 0x0a),
           (0x09, 0x00, 1, 0x10, 0x08),
           (0x79, 0x00, 1, 0x80, 0xc8),
           (0x99, 0x01, 0, 0x00, 0x89),
           (0xff, 0xff, 1, 0x55, 0x89)]
    sbc = [(0x42, 0x42, 1, 0x00, 0x0b),
           (0x10, 0x00, 0, 0x09, 0x09),
           (0x00, 0x01, 1, 0x99, 0x88),
           (0x80, 0x01, 1, 0x79, 0x49),
           (0x00, 0x0f, 1, 0x9b, 0x88)]
    for name, opcode, cases in [('ADC', 0x69, adc), ('SBC', 0xe9, sbc)]:
        code = bytearray()
        for a, rhs, carry, result, flags in cases:
            # SED, CLV, SEC/CLC, LDA, ADC/SBC, PHP. Save P before printing A
            # and the masked status via the Apple 1 monitor's PRBYTE routine.
            code.extend([0xf8, 0xb8, 0x38 if carry else 0x18, 0xa9, a, opcode, rhs, 0x08,
                         0xd8, 0x20, 0xdc, 0xff, 0x68, 0x29, 0xcb, 0x20, 0xdc, 0xff])
        code.extend([0x4c, 0x1f, 0xff])  # Return to the monitor
        program = work / (name + '.hex')
        program.write_text(''.join('%04X: %s\n' % (0x1000+i, code[i:i+8].hex(' '))
                                   for i in range(0, len(code), 8)))
        rc, out = ntvao([program], work)
        out = out.strip()
        if rc or len(out) != 4 * len(cases):
            raise Failure('%s exited with %d, output %r' % (name, rc, out))
        for i, (a, rhs, carry, result, flags) in enumerate(cases):
            got = out[4*i:4*i+4]
            if got != '%02X%02X' % (result, flags):
                raise Failure('%s A=%02X operand=%02X C=%d expected A/P=%02X/%02X, got %s/%s' %
                              (name, a, rhs, carry, result, flags, got[:2], got[2:]))
    return 'ADC and SBC results and flags passed'


# (hex file in the repo root, start address or None for the file's first address)
PROGRAMS = [('hello.hex', None), ('ttt1.hex', None), ('ttt1k.hex', None), ('tttcc65.hex', None),
            ('tttaztec.hex', '0x1030')]


def check_programs(update, work):
    def one(item):
        name, start = item
        return item, ntvao(([] if start is None else ['-a:' + start]) + [ROOT / name], work)

    notes = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=len(PROGRAMS)) as pool:
        for (name, _), (rc, out) in pool.map(one, PROGRAMS):
            if rc != 0:
                raise Failure('%s exited with %d:\n%s' % (name, rc, out[-500:]))
            n = baseline('program_' + Path(name).stem, stable(out), update)
            if n:
                notes.append(name + ': ' + n)
    return '%d programs' % len(PROGRAMS) + ('; ' + '; '.join(notes) if notes else '')


def run_basic(name, program, work):
    # CALL -225 jumps to FF1F, where -x exits ntvao after BASIC returns to the prompt.
    keys = work / (name + '.txt')
    keys.write_bytes((program.rstrip() + '\nCALL -225\n').replace('\n', '\r').encode('latin-1'))
    rc, out = ntvao(['-x', '-a:0xe000', '-l:' + str(keys)], work)
    text = stable(out)
    if rc != 0 or '***' in text or '>RUN\n' not in text:
        raise Failure('%s exited with %d:\n%s' % (name, rc, text[-800:]))
    return text[text.index('>RUN\n'):]


def check_basic(update, work):
    # Only reduce the longer tic-tac-toe benchmark. The other files include RUN.
    program = (ROOT / 'ttta1.bas').read_text(encoding='latin-1').replace('\r\n', '\n')
    if '\n40 for l = 1 to 10\n' not in program:
        raise Failure('ttta1.bas no longer has line "40 for l = 1 to 10"')
    program = program.replace('\n40 for l = 1 to 10\n', '\n40 for l = 1 to 1\n')
    result = run_basic('ttta1.bas', program + '\nRUN\n', work)
    if 'FINAL MOVE COUNT (6493 EXPECTED): 6493' not in result:
        raise Failure('unexpected ttta1.bas result:\n' + result[-800:])
    n = baseline('basic_ttta1', result, update)

    for name in ('sieve', 'e'):
        source = ROOT / (name + '.bas')
        result = run_basic(source.name, source.read_text(encoding='ascii'), work)
        # The BASIC and Aztec C programs compute the same results.
        expected = (BASE / ('aztec_' + name + '.txt')).read_text(encoding='ascii').strip().upper()
        if result != '>RUN\n' + expected + '\n\n>CALL -225\n':
            raise Failure('%s expected %s, got:\n%s' % (source.name, expected, result[-800:]))
    return 'ttta1.bas (1 iteration), sieve.bas, e.bas' + ('; ' + n if n else '')


DISASM_HARNESS = r'''
#include "mos6502.cxx"
#include <stdio.h>
CDJLTrace tracer;
uint8_t mos6502_invoke_hook( void ) { return 0; }
void mos6502_invoke_halt( void ) {}
uint8_t mos6502_apple1_load( uint16_t ) { return 0; }
void mos6502_apple1_store( uint16_t ) {}
void mos6502_hard_exit( const char *, uint8_t ) { exit( 1 ); }

int main()
{
    for ( int op = 0; op < 256; op++ )
    {
        memory[ 0x1000 ] = (uint8_t) op;
        memory[ 0x1001 ] = 0x34;
        memory[ 0x1002 ] = 0x12;
        printf( "%02x %s\n", op, cpu.render_operation( 0x1000 ) );
    }
    return 0;
}
'''


def check_cycles(update, work):
    if not compiler():
        return 'SKIP: no C++ compiler'
    exe = build_cxx((TESTS / 'cycles.cxx').read_text(), work, 'cycles', [str(ROOT / 'mos6502.cxx')])
    rc, out = run([exe], work)
    if rc:
        raise Failure(out[:500])
    return out.strip()


def check_disasm(update, work):
    if not compiler():
        return 'SKIP: no C++ compiler'
    exe = build_cxx(DISASM_HARNESS, work, 'dis')
    # The Windows C runtime writes \r\n in text mode; the baseline uses \n.
    text = subprocess.run([str(exe)], stdout=subprocess.PIPE, check=True).stdout.decode().replace('\r\n', '\n')
    lines = text.count('\n')
    path = BASE / 'disasm.txt.gz'
    if update or not path.exists():
        BASE.mkdir(exist_ok=True)
        with gzip.open(path, 'wt', newline='\n') as f:
            f.write(text)
        return '%d opcodes; baseline written' % lines
    with gzip.open(path, 'rt') as f:
        want = f.read()
    if want != text:
        diffs = [(a, b) for a, b in zip(want.split('\n'), text.split('\n')) if a != b]
        first = diffs[0] if diffs else ('%d lines' % want.count('\n'), '%d lines' % lines)
        raise Failure('%d opcodes disassemble differently, e.g.\n      want: %s\n      got:  %s' %
                      (len(diffs), first[0], first[1]))
    return '%d opcodes' % lines


AZTEC = ROOT / 'aztec'
LEELIB = ['SUP', 'CRT0', 'SAMAIN', 'STACK', 'ISTACK', 'SHIFT']
# (sample source, DOS name, ln65 -B -C -D -U addresses, libraries), as in each sample's m.bat. lee.lib is
# Apple 1's cut-down runtime; it lacks integer division, so C.LIB follows it.
AZTEC_SAMPLES = [('ttt/ttt.c', 'TTT', ('1000', '1030', '1000', '2200'), ['LEE.LIB', 'C.LIB']),
                 ('sieve/SIEVE.C', 'SIEVE', ('1000', '1030', '1000', '2200'), ['LEE.LIB', 'C.LIB']),
                 ('e/e.c', 'E', ('200', '230', 'b00', 'c00'), ['C.LIB'])]


def find(folder, name):
    # Tools on case-sensitive hosts may write ttt.bin for TTT.BIN.
    for f in folder.iterdir():
        if f.name.upper() == name.upper():
            return f
    return None


def check_aztec(update, work):
    if not NTVDM.exists():
        return 'SKIP: ntvdm not found at %s (set NTVDM)' % NTVDM
    if not compiler():
        return 'SKIP: no C++ compiler for a1hex'
    a1hex = work / ('a1hex' + EXE)
    r = subprocess.run([compiler(), '-O1', str(ROOT / 'a1hex' / 'a1hex.cxx'), '-o', str(a1hex)],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode != 0:
        raise Failure('a1hex did not compile:\n' + r.stdout.decode(errors='replace')[-1500:])

    # Everything goes in one folder with uppercase names, so -u lets the DOS tools find them on any host.
    build = work / 'build'
    build.mkdir()
    for tool in ('CG65.EXE', 'AS65.EXE', 'LN65.EXE', 'LB65.EXE'):
        shutil.copy(AZTEC / 'BIN' / tool, build / tool)
    shutil.copytree(AZTEC / 'INCLUDE', build / 'INCLUDE')
    shutil.copy(AZTEC / 'LIB' / 'C.LIB', build / 'C.LIB')
    for f in (AZTEC / 'leelib').iterdir():
        if f.suffix.upper() in ('.A65', '.H'):
            shutil.copy(f, build / f.name.upper())
    shutil.copy(AZTEC / 'shared' / 'start.a', build / 'START.A')
    shutil.copy(AZTEC / 'shared' / 'a1.c', build / 'A1.C')

    def dos(*args):
        rc, out = run([NTVDM, *([] if WINDOWS else ['-u']), '-c', *args], build)
        if rc != 0:
            raise Failure('%s exited with %d:\n%s' % (' '.join(args), rc, out[-800:]))
        return out

    for name in LEELIB:
        dos('AS65', '-L', '-O', name + '.O', name + '.A65')
    dos('LB65', 'LEE', *LEELIB)
    dos('AS65', '-L', '-O', 'START.O', 'START.A')

    notes = []
    for source, name, (base, code, data, udata), libraries in AZTEC_SAMPLES:
        shutil.copy(AZTEC / source, build / (name + '.C'))
        dos('CG65', '-A', '+B', '-IINCLUDE', '-T', '-O', name + '.A', name + '.C')
        dos('AS65', '-L', '-O', name + '.O', name + '.A')
        out = dos('LN65', '-T', '-V', '-O', name + '.BIN', '-B', base, '-C', code, '-D', data, '-U', udata,
                  'START.O', name + '.O', *libraries)
        binary = find(build, name + '.BIN')
        if not binary or 'Undefined' in out:
            raise Failure('%s did not link:\n%s' % (name, out[-800:]))
        rc, out = run([a1hex, '-a:0x' + base, binary.name], build)
        hexfile = find(build, name + '.HEX')
        if rc != 0 or not hexfile:
            raise Failure('a1hex failed for %s:\n%s' % (name, out[-500:]))
        rc, out = ntvao(['-a:0x' + code, hexfile.name], build)
        if rc != 0:
            raise Failure('%s exited with %d:\n%s' % (name, rc, out[-500:]))
        n = baseline('aztec_' + name.lower(), stable(out), update)
        if n:
            notes.append(name.lower() + ': ' + n)
    return 'lee.lib, ' + ', '.join(sample[1].lower() for sample in AZTEC_SAMPLES) + ('; ' + '; '.join(notes) if notes else '')


def check_i8008(update, work):
    ca65 = os.environ.get('CA65') or shutil.which('ca65')
    ld65 = os.environ.get('LD65') or shutil.which('ld65')
    if not (ca65 and ld65):
        return "SKIP: cc65's ca65 and ld65 not found (or set CA65 and LD65)"
    if not (NTV8008 / ('ntv8008' + EXE)).exists():
        return 'SKIP: ntv8008 not built in %s (set NTV8008 to its folder)' % NTV8008
    r = subprocess.run([sys.executable, str(ROOT / 'i8008' / 'test.py'), '--ntvao', str(EMU), '--ntv8008', str(NTV8008)],
                       cwd=ROOT / 'i8008', stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       timeout=600, env=dict(os.environ, CA65=ca65, LD65=ld65))
    out = r.stdout.decode(errors='replace').replace('\r\n', '\n')
    if r.returncode != 0:
        raise Failure('i8008/test.py failed:\n' + out[-1500:])
    matched = re.findall(r'^(\S+): matched$', out, re.M)
    return '%d programs match ntv8008 (%s)' % (len(matched), ', '.join(matched))


CHECKS = [('functest', check_functest), ('decimal', check_decimal), ('programs', check_programs), ('basic', check_basic),
          ('cycles', check_cycles), ('disasm', check_disasm), ('aztec', check_aztec), ('i8008', check_i8008)]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('-k', action='append', default=[], help='run only checks whose name contains this')
    ap.add_argument('--update', action='store_true', help='rewrite baselines')
    args = ap.parse_args()

    if not EMU.exists():
        sys.exit('ntvao not found at %s: build it first (m.sh or m.bat), or set NTVAO' % EMU)

    checks = [(name, fn) for name, fn in CHECKS if not args.k or any(k in name for k in args.k)]
    failed = 0
    start = time.time()
    with tempfile.TemporaryDirectory() as tmp:
        def one(item):
            name, fn = item
            t = time.time()
            work = Path(tmp) / name
            work.mkdir()
            try:
                detail = fn(args.update, work)
                status = 'SKIP' if detail.startswith('SKIP') else 'PASS'
                return '%s  %-8s %5.1fs  %s' % (status, name, time.time() - t, detail.replace('SKIP: ', '')), False
            except (Failure, subprocess.TimeoutExpired, OSError) as e:
                return 'FAIL  %-8s %5.1fs  %s' % (name, time.time() - t, e), True

        # The checks are independent, so run them at once and print each result in order as it is ready.
        with concurrent.futures.ThreadPoolExecutor(max_workers=len(checks) or 1) as pool:
            for line, bad in pool.map(one, checks):
                failed += bad
                print(line)
                sys.stdout.flush()
    print('%s in %.1fs' % ('FAILED: %d check(s)' % failed if failed else 'all passed', time.time() - start))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
