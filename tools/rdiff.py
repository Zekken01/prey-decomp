"""Filter tools/one.sh output: drop diff hunks that differ only in address immediates.

Usage: tools/one.sh engine <file> <syms...> | python tools/rdiff.py
Prints each function header, then only the -/+ lines that remain after
replacing every hex immediate of 3+ digits with X. A function with no
lines left under its header matches apart from relocations.
"""
import re
import sys


def norm(line):
    return re.sub(r'\$?0x[0-9a-f]{3,}', 'X', line[8:])


def main():
    minus, plus = [], []

    def flush():
        a = [norm(x) for x in minus]
        b = [norm(x) for x in plus]
        if a != b:
            for x in minus:
                print(x)
            for x in plus:
                print(x)

    for line in sys.stdin.read().splitlines():
        if line.startswith('=='):
            flush()
            minus.clear()
            plus.clear()
            print(line)
        elif line.startswith('-'):
            minus.append(line)
        elif line.startswith('+'):
            plus.append(line)
    flush()


if __name__ == '__main__':
    main()
