#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <initializer_list>
#include "djltrace.hxx"
#include "mos6502.hxx"

CDJLTrace tracer;
uint8_t mos6502_invoke_hook() { abort(); }
void mos6502_invoke_halt() { abort(); }
uint8_t mos6502_apple1_load(uint16_t) { abort(); }
void mos6502_apple1_store(uint16_t) { abort(); }
void mos6502_hard_exit(const char *, uint8_t) { abort(); }

static int checks, failures;

static void step(unsigned expected, uint16_t next)
{
    unsigned pc = cpu.pc;
    unsigned actual = cpu.emulate(1);
    ++checks;
    if (actual != expected || cpu.pc != next)
    {
        printf("$%02X at $%04X got %u cycles, PC $%04X, expected %u cycles, PC $%04X\n",
               memory[pc], pc, actual, cpu.pc, expected, next);
        ++failures;
    }
}

int main()
{
    for (int s = 0; s < 256; ++s)
    {
        cpu.sp = s;
        cpu.pc = 0x200;
        cpu.a = 5;
        cpu.x = 6;
        cpu.y = 7;
        cpu.fInterruptDisable = s & 1;
        cpu.fNegative = (s & 2) != 0;
        cpu.fOverflow = (s & 4) != 0;
        cpu.fDecimal = (s & 8) != 0;
        cpu.fZero = (s & 16) != 0;
        cpu.fCarry = (s & 32) != 0;
        for (int i = 0; i < 256; ++i)
            memory[0x100 + i] = i ^ s;
        memory[0xfffc] = 0x34;
        memory[0xfffd] = 0x12;
        cpu.soft_reset();
        step(7, 0x1234);
        if (cpu.sp != (uint8_t)(s - 3) || !cpu.fInterruptDisable ||
            cpu.a != 5 || cpu.x != 6 || cpu.y != 7 ||
            cpu.fNegative != ((s & 2) != 0) || cpu.fOverflow != ((s & 4) != 0) ||
            cpu.fDecimal != ((s & 8) != 0) || cpu.fZero != ((s & 16) != 0) ||
            cpu.fCarry != ((s & 32) != 0))
            ++failures;
        for (int i = 0; i < 256; ++i)
            if (memory[0x100 + i] != (i ^ s)) ++failures;
    }

    // Both JSR operands overlap the return address on the stack.
    cpu = {};
    cpu.pc = 0x17b;
    cpu.sp = 0x7d;
    memory[0x17b] = 0x20;
    memory[0x17c] = 0x55;
    memory[0x17d] = 0x13;
    step(6, 0x155);

    cpu = {};
    cpu.pc = 0x203;
    cpu.sp = 0;
    memory[0x203] = 0x20;
    memory[0x204] = 0x40;
    memory[0x205] = 2;
    step(6, 0x240);
    if (cpu.sp != 0xfe || memory[0x100] != 2 || memory[0x1ff] != 5) ++failures;

    for (int op = 0x10; op <= 0xf0; op += 0x20)
    {
        // Include crossings in both directions and an operand at the end of a page.
        for (int pc : {0x200, 0x2fd, 0x2fe, 0xfffe})
        for (bool taken : {false, true})
        {
            cpu = {};
            cpu.pc = pc;
            cpu.fNegative = cpu.fOverflow = cpu.fCarry = cpu.fZero = taken == bool(op & 0x20);
            memory[pc] = op;
            memory[pc+1] = pc == 0x2fe ? 0xff : 1;
            bool crosses = pc == 0x2fd || pc == 0x2fe;
            step(taken ? 3 + crosses : 2, pc + 2 + (taken ? int8_t(memory[pc+1]) : 0));
        }
    }

    // All indexed reads with variable timing, plus fixed-time stores and RMW.
    for (int op : {0x11,0x31,0x51,0x71,0xb1,0xd1,0xf1,
                   0x19,0x39,0x59,0x79,0xb9,0xbe,0xd9,0xf9,
                   0x1d,0x3d,0x5d,0x7d,0xbc,0xbd,0xdd,0xfd,
                   0x91,0x99,0x9d,0x1e,0x3e,0x5e,0x7e,0xde,0xfe})
    for (int base : {0x40fe, 0x40ff, 0xffff})
    {
        cpu = {};
        cpu.pc = 0x200;
        bool indirect = (op & 31) == 0x11;
        bool useY = indirect || (op & 31) == 0x19 || op == 0xbe;
        cpu.x = !useY;
        cpu.y = useY;
        memory[0x200] = op;
        memory[0x201] = indirect ? 0xff : uint8_t(base);
        memory[0x202] = base >> 8;
        memory[0xff] = uint8_t(base);
        memory[0] = base >> 8;
        unsigned expected = (indirect ? 5 : 4) + (base != 0x40fe);
        if (op == 0x91) expected = 6;
        if (op == 0x99 || op == 0x9d) expected = 5;
        if ((op & 31) == 0x1e && op != 0xbe) expected = 7;
        step(expected, indirect ? 0x202 : 0x203);
    }
    printf("%d cycle checks, %d failures\n", checks, failures);
    return failures != 0;
}
