#!/usr/bin/env python3
"""Let Wine's setjmp/longjmp work on a stack that is not 16-byte aligned.

usage: patch-ntdll-setjmp.py IN.dll OUT.dll

The browser engine in the McMaster-Carr add-in (EO.WebEngine) calls into its code through a generated
thunk that leaves the stack 8 bytes off. Windows' heap does not care. Wine's RtlAllocateHeap reaches
RtlInterlockedPopEntrySList, whose __TRY puts a jmp_buf on that stack, and __wine_setjmpex saves
xmm6-xmm15 into it with movdqa, which faults on an unaligned address: the page processes crashed over
and over and no JavaScript ran. The ten saves and ten restores of both setjmp and both longjmp entry points become movdqu (prefix F3 instead of 66),
the same operation without the alignment requirement. Exits non-zero, writing nothing, if this build
does not look as expected.
"""
import sys


def moves(opcode):
    """movdqa between xmm6..xmm15 and 0x60..0xf0(%rcx), as one byte string per instruction"""
    out = [bytes([0x66, 0x0f, opcode, 0x71, 0x60]), bytes([0x66, 0x0f, opcode, 0x79, 0x70])]
    out += [bytes([0x66, 0x44, 0x0f, opcode, 0x81 + 8 * i, 0x80 + 0x10 * i, 0, 0, 0]) for i in range(8)]
    return out


def main():
    data = bytearray(open(sys.argv[1], 'rb').read())
    for opcode in (0x7f, 0x6f):                 # store (setjmp), load (longjmp)
        insns = moves(opcode)
        block = b''.join(insns)
        # two of each: __wine_setjmpex and NTDLL__setjmpex save, __wine_longjmp and longjmp_regs restore
        if data.count(block) != 2:
            sys.exit('patch-ntdll-setjmp: expected two blocks of %s, found %d'
                     % ('saves' if opcode == 0x7f else 'restores', data.count(block)))
        at = data.find(block)
        while at >= 0:
            for insn in insns:
                data[at] = 0xf3
                at += len(insn)
            at = data.find(block, at)
    open(sys.argv[2], 'wb').write(data)


if __name__ == '__main__':
    main()
