#!/usr/bin/env python3
"""List the places in the Windows x86 game where MSVC computes float math on the x87 stack in two or more steps.

Why (Lib/FloatReturnConvention.h): 32-bit x86 returns a float in the x87 register ST0, and MSVC goes on computing
with it there. setFPMode() sets the x87 precision to 24 bits, so on a real x86 CPU each step rounds like SSE does on
the other platforms. The x86 emulator of Windows on Arm (the Parallels VM) ignores the precision control and computes
x87 steps in double: two dependent steps before the result is stored as a float can round differently, and the logic
CRCs part (the Training01 desync, 07/12/2026). One step alone is safe (an exact float product, sum or quotient
rounded to double and then to float gives the float result).

Usage (on the Mac, with Homebrew LLVM):
    find-x87-math.py <GeneralsXZH.exe> [--all]
The PDB must lie next to the exe (the CI's Windows build has it; the VM's C:\\endgame holds both). Prints
"file:line  function" for every chain in game logic code (GameLogic, Common, Lib, WWMath, gamemath); --all prints the
client and rendering code too. The exit code is the number of chains printed.
"""
import pathlib
import re
import subprocess
import sys

LLVM = pathlib.Path('/opt/homebrew/opt/llvm/bin')
ARITHMETIC = re.compile(r'^(fadd|fsub|fsubr|fmul|fdiv|fdivr|faddp|fsubp|fsubrp|fmulp|fdivp|fdivrp|fsqrt|fiadd|fisub|'
                        r'fisubr|fimul|fidiv|fidivr)$')
STORE = re.compile(r'^(fst|fstp|fist|fistp|fisttp)$')
LOGIC_PATH = re.compile(r'GameEngine/Source/(GameLogic|Common)|Libraries/Source/(Lib|WWVegas/WWMath)|gamemath')


def chain_addresses(executable):
    """The first instruction of each run of two or more x87 arithmetic steps with no float store between them."""
    disassembly = subprocess.run([str(LLVM / 'llvm-objdump'), '-d', '--no-show-raw-insn', '--x86-asm-syntax=intel',
                                  str(executable)], capture_output=True, text=True, check=True).stdout
    addresses = []
    steps = 0
    first = None
    for line in disassembly.splitlines():
        match = re.match(r'\s*([0-9a-f]+):\s+(\S+)\s*(.*)', line)
        if not match:
            continue
        address = int(match.group(1), 16)
        operation = match.group(2)
        operands = match.group(3)
        if ARITHMETIC.match(operation):
            steps += 1
            if first is None:
                first = address
            if steps == 2:
                addresses.append(first)
        elif STORE.match(operation):
            # A store to a 32-bit float rounds; one to a double, an extended or a register does not.
            if 'qword' in operands or 'tbyte' in operands or 'st(' in operands:
                continue
            steps = 0
            first = None
        elif operation in ('ret', 'call') or operation.startswith('j'):
            steps = 0
            first = None
    return addresses


def main():
    if len(sys.argv) < 2:
        print(__doc__, file=sys.stderr)
        return 100
    executable = pathlib.Path(sys.argv[1])
    everything = '--all' in sys.argv[2:]
    addresses = chain_addresses(executable)
    symbolized = subprocess.run([str(LLVM / 'llvm-symbolizer'), '--obj=' + str(executable)] + [hex(a) for a in addresses],
                                capture_output=True, text=True, check=True).stdout.strip().split('\n\n')
    places = set()
    for block in symbolized:
        lines = block.split('\n')
        if len(lines) < 2:
            continue
        location = re.sub(r':0$', '', lines[1].replace('\\', '/'))
        location = re.sub(r'^.*?/(GeneralsMD|Generals|Core|build)/', r'\1/', location)
        if everything or LOGIC_PATH.search(location):
            places.add((location, lines[0]))
    for location, function in sorted(places):
        print(f'{location}\t{function}')
    return min(len(places), 255)


if __name__ == '__main__':
    sys.exit(main())
