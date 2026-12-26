"""Проверка генератора без доступа к серверу. Эталон исполняет текст листинга."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

EXE = sys.argv[1]
MASK = 2**32 - 1


def signed(x):
    return x - (MASK + 1) if x > MASK // 2 else x


def run(assembly, data=b''):
    labels, memory, program = {}, {}, []
    for line in assembly.splitlines():
        line = line.partition(';')[0].strip()
        if not line or line.startswith('['):
            continue
        if ':' in line:
            name, line = line.split(':', 1)
            assert name not in labels
            labels[name] = len(program)
        fields = line.replace(',', ' ').split()
        if not fields:
            continue
        if fields[0] == 'dd':
            memory[name] = int(fields[1])
        elif fields[0] == 'db':
            labels[name] = len(memory)
            for item in fields[1:]:
                memory[len(memory)] = int(item)
        else:
            program.append(fields)
    registers = dict.fromkeys(('r0', 'r1', 'r2', 'r3'), 0)
    out = bytearray()
    stream = iter(data)
    stack = []
    pc = fp = 0
    for _ in range(100000):
        op, *args = program[pc]
        pc += 1
        if op == 'hlt':
            assert not stack and not fp
            return bytes(out)
        if op == 'leave':
            del stack[fp:]
            fp = stack.pop()
            continue
        x = args[0]
        if op == 'jmp':
            pc = labels[x]
        elif op in ('jz', 'jnz'):
            if bool(registers[x]) == (op == 'jnz'):
                pc = labels[args[1]]
        elif op == 'call':
            stack.append(pc)
            pc = labels[x]
        elif op == 'enter':
            stack.append(fp)
            fp = len(stack)
            stack.extend([0] * (int(x) // 4))
        elif op == 'ret':
            pc = stack.pop()
            if int(x):
                del stack[-(int(x) // 4):]
        elif op == 'rb':
            registers[x] = next(stream, 0)
        elif op == 'wb':
            out.append(registers[x] & 255)
        elif op == 'push':
            stack.append(registers[x])
        elif op == 'pop':
            registers[x] = stack.pop()
        elif op in ('arg', 'lget', 'lset'):
            pos = fp + (-1 if op == 'arg' else 1) * (int(args[1]) // 4)
            if op == 'lset':
                stack[pos] = registers[x]
            else:
                registers[x] = stack[pos]
        elif op == 'load':
            registers[x] = memory[args[1]]
        elif op == 'ldbyte':
            registers[x] = memory[registers[args[1]]]
        elif op == 'li':
            registers[x] = labels[args[1]] if args[1] in labels else int(args[1])
        elif op in ('bnot', 'lnot'):
            v = registers[args[1]]
            registers[x] = (~v & MASK) if op == 'bnot' else int(not v)
        else:
            a, b = (registers[t] for t in args[1:])
            if op in ('div', 'mod', 'lt', 'le', 'gt', 'ge'):
                a, b = signed(a), signed(b)
            if op in ('udiv', 'umod', 'ule', 'ult', 'ugt', 'uge'):
                op = op[1:]
            value = {
                'add': lambda: a + b, 'sub': lambda: a - b, 'mul': lambda: a * b,
                'div': lambda: int(a / b), 'mod': lambda: a - int(a / b) * b,
                'eq': lambda: a == b, 'ne': lambda: a != b, 'gt': lambda: a > b,
                'ge': lambda: a >= b, 'lt': lambda: a < b, 'le': lambda: a <= b,
                'shl': lambda: a << b, 'shr': lambda: a >> b, 'band': lambda: a & b,
                'bor': lambda: a | b, 'bxor': lambda: a ^ b
            }[op]()
            registers[x] = value & MASK
    raise AssertionError('execution limit exceeded')


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    listing = root / 'result.asm'
    src = root / 'test.spo'

    def compile_files(*paths, error=None, graphs=False):
        cmd = [EXE, '--asm', listing]
        if graphs:
            cmd += ['-o', root / 'graphs']
        listing.unlink(missing_ok=True)
        p = subprocess.run([*cmd, *paths], text=True, capture_output=True, timeout=15)
        if error:
            assert p.returncode == 1 and error in p.stderr and not listing.exists(), p.stderr
            return
        assert p.returncode == 0 and not p.stderr and not p.stdout, p.stderr
        return listing.read_text()

    asm = compile_files('examples/lab3/basic.spo')
    assert run(asm) == b'A\n'
    assert not list(root.glob('*.dot'))
    typed = subprocess.check_output([EXE, '--typed', 'examples/lab3/basic.spo'], text=True)
    assert r'[int]\n*' in typed and r'[bool]\n==' in typed
    subprocess.run(['dot', '-Tsvg'], input=typed.encode(), check=True, stdout=subprocess.DEVNULL)
    assert 'mul r0, r1, r0' in asm and 'call fn_sum' in asm
    assert run(compile_files('examples/lab3/own.spo')) == b'?\n'
    calc = compile_files('examples/lab3/calculator.spo', graphs=True)
    assert (root / 'graphs/calculator.main.dot').is_file()
    assert (root / 'graphs/calls.dot').is_file()
    for text, result in [('17 + 25', '42'), ('7-23', '-16'), ('-17 * 12', '-204'),
                         ('1234 / -3', '-411'), ('-33 % 10', '-3'), ('0+0', '0'),
                         ('7/0', 'ERR'), ('3%0', 'ERR'), ('3?4', 'ERR'), ('4+2a', 'ERR'),
                         ('1\n+\n2', '3'), ('-2147483648+0', '-2147483648')]:
        assert run(calc, (text + '\n').encode()) == (result + '\n').encode(), text
    lib = root / 'lib.spo'
    lib.write_text('int inc(int n) { inc = ++n; }')
    src.write_text('int inc(int n); int writeByte(int c); int main(){ int x=0;'
                   'do {x=inc(x); if(x==3) break;} while(x<10);'
                   'if(true || (1/0==0)) writeByte(x+0x30);'
                   'string s="ok"; writeByte(s[0b1]); main=0; }')
    assert run(compile_files(src, lib)) == b'3k'
    src.write_text('int writeByte(int c); int main(){ int x, y=60; x=y+5; writeByte(x); main=0; }')
    assert run(compile_files(src)) == b'A'
    for bad, message in [
        ('main(){}', 'missing return type'), ('int f(x); int main(){}', 'missing parameter'),
        ('int main(){bool q=1;}', 'incompatible assignment'),
        ('int main(){if(1){} }', 'condition must be bool'),
        ('int main(){x=1;}', 'unknown variable'),
        ('int main(){int x, x;}', 'duplicate variable'),
        ('int main(){f();}', 'unknown function'),
        ('int f(int n); int main(){ f(1); }', 'undefined function'),
        ('int f(int n); bool f(int n){} int main(){}', 'conflicting signature'),
        ('int main(){ int x=4294967296; }', 'outside 32 bits'),
        ('int readByte(); int main(){ readByte(1); }', 'wrong argument count'),
        ('int writeByte(int c); int main(){ writeByte(false); }', 'invalid argument type'),
        ('int main(){ bool x = 1 && true; }', 'expected bool'),
        ('int main(){ ++2; }', 'expected variable'),
        ('int f(){}', 'missing int main'),
    ]:
        src.write_text(bad)
        compile_files(src, error=message)
    target = Path('vm/spo17.target.pdsl').read_text()
    names = set(re.findall(r'instruction (\w+) =', target))
    assert names == set(re.findall(r'mnemonic (\w+)\(', target))
    tests = '\n'.join(Path('vm', f).read_text() for f in ('check.asm', 'echo.asm'))
    assert names <= set(re.findall(r'^    (\w+)', tests, re.M))
print('PASS: linear code, signatures, frames, branches, constants, calculator and ISA coverage')
