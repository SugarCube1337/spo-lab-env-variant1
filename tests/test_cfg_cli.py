"""Проверка CLI второй лабораторной в отдельном временном каталоге."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET


def run(*args, success=True):
    result = subprocess.run([sys.argv[1], *args], capture_output=True, text=True)
    assert result.returncode == (0 if success else 1), result.stderr
    assert not result.stdout
    if success:
        assert not result.stderr, result.stderr
    return result.stderr


def read_output(mode, *files):
    result = subprocess.run([sys.argv[1], mode, *files], capture_output=True,
                            text=True, encoding="utf-8", timeout=10)
    assert result.returncode == 0 and not result.stderr, result.stderr
    return result.stdout


def dump(*files):
    return read_output("--dump", *files)


def check_operations(*files):
    graph = read_output("--operations", *files)
    # Восстанавливаем связи по отступам текстового дерева.
    parents, kinds, edges = [], [], set()
    roots = 0
    for line in dump(*files).splitlines():
        if not line.startswith("    "):
            continue
        depth = (len(line) - len(line.lstrip())) // 2 - 2
        del parents[depth:]
        if parents:
            edges.add((parents[-1], len(kinds)))
        else:
            roots += 1
        parents.append(len(kinds))
        kinds.append(line.split()[0])
    assert re.findall(r'n\d+ \[label="([^"\\]+)', graph) == kinds
    assert {(int(a), int(b)) for a, b in re.findall(r'n(\d+) -> n(\d+)', graph)} == edges
    svg = subprocess.run(["dot", "-Tsvg"], input=graph.encode(), capture_output=True, check=True)
    groups = list(ET.fromstring(svg.stdout).iter("{http://www.w3.org/2000/svg}g"))
    assert sum(g.get("class") == "cluster" for g in groups) == roots
    if kinds:
        assert sum(g.get("class") == "node" for g in groups) == len(kinds)
    return graph


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    linear = root / "linear.spo"
    linear.write_text("int sum(int a, int b); main(){ int x = 2 + 3 * 4; sum(x, x); }")
    text = dump(linear, "examples/lab2/flow.spo")
    graph = check_operations(linear, "examples/lab2/flow.spo")
    assert "main()   /   B1   BASIC" in graph and "B1   CONDITION" in graph
    assert 'label="*"' in graph and 'label="+"' in graph
    extended = check_operations("examples/extended.spo")
    values = dump("examples/extended.spo")
    assert "type int[,]" in values and "type int[]" in values
    for token in ("0x2A", "0b101", "10", "'Z'", "true", r'"hello\\n"'):
        assert f"literal {token}\n" in values
        assert "literal\\n" + token.replace("\\", "\\\\").replace('"', '\\"') in extended
    for symbol in ("&&", "||", "!", ">=", "!=", "<<", "[]"):
        assert f'label="{symbol}"' in extended
    assert [f.name for f in root.iterdir()] == [linear.name]
    assert "int sum(int a, int b)  [prototype]" in text
    assert "B0 ENTRY -> B1\n  B1 BASIC -> B2\n    seq" in text
    assert ("+\n"
            "            literal 2\n"
            "            *\n"
            "              literal 3\n"
            "              literal 4") in text
    assert "call\n        id sum" in text
    choose, countdown = text.split("countdown(int x)")
    assert "B1 CONDITION  true -> B2  false -> B3" in choose
    assert "B2 BASIC -> B4" in choose and "B3 BASIC -> B4" in choose
    countdown, repeat = countdown.split("repeat(int x)")
    assert "B2 BASIC -> B1" in countdown
    assert "B2 CONDITION  true -> B1  false -> B3" in repeat
    assert "usage" in run("--dump", success=False)
    assert "usage" in run("--operations", success=False)
    assert "break outside loop" in run("--operations", "examples/lab2/invalid.spo", success=False)
    assert "break outside loop" in run("--dump", "examples/lab2/invalid.spo", success=False)

    # В примере Pastebin break и continue переданы как строки.
    sample = "examples/lab2/pastebin.spo"
    check_operations(sample)
    text = dump(sample)
    assert 'literal "break"' in text and 'literal "continue"' in text
    assert not re.search(r"^ +break$", text, re.M)
    assert text.count(" CONDITION ") == 19
    assert re.search(r"^ +=$", text, re.M) and re.search(r"^ +\+$", text, re.M)
    graphs = root / "pastebin"
    run("-o", graphs, sample)
    calls = (graphs / "calls.dot").read_text()
    for callee in ("printf", "x", "y", "z"):
        assert f'"main" -> "{callee}"' in calls
    assert "break" not in calls and "continue" not in calls

    # Обе ветви пусты, но переходов по условию всё равно два.
    branch = root / "branch.spo"
    branch.write_text("test(x){ if(x){} else {} }")
    branch_dir = root / "branch"
    run("-o", branch_dir, branch)
    graph = (branch_dir / "branch.test.dot").read_text()
    assert re.findall(r"^  B\d+ -> .*", graph, re.M) == [
        "  B0 -> B1;", '  B1 -> B2 [label="true"];', '  B1 -> B2 [label="false"];'
    ]

    lib = root / "lib.spo"
    lib.write_text("int foo(n); int foo(n){ if(n) foo(n-1); "
                   "while(n){ if(n) break; else break; unreachable(); } }")
    app = root / "my app"
    app.mkdir()
    main = app / "program.spo"
    main.write_text(r'main(){ if (ready()) foo(bar(1)); log("a\"b"); }')
    assert 'label="break"' in check_operations(lib, main)
    empty = root / "empty.spo"
    empty.write_text("external(); empty(){}")
    assert "No operations" in check_operations(empty)
    run(lib, main)
    assert (root / "lib.foo.dot").is_file()
    assert "entry" in (root / "lib.foo.dot").read_text()
    assert (app / "program.main.dot").is_file()
    assert not (root / "calls.dot").exists()
    calls = (app / "calls.dot").read_text()
    for target in ("ready", "foo", "bar", "log"):
        assert f'"main" -> "{target}"' in calls
    assert '"foo" -> "foo"' in calls
    assert "unreachable" not in calls
    for graph in root.rglob("*.dot"):
        subprocess.run(["dot", "-Tsvg", graph], check=True, stdout=subprocess.DEVNULL)

    out = root / "result"
    run("-o", out, "examples/extended.spo")
    assert {f.name for f in out.iterdir()} == {
        "extended.main.dot", "extended.sum.dot", "extended.process.dot", "calls.dot"
    }
    assert "declaration only" in (out / "extended.sum.dot").read_text()
    assert "break" in (out / "extended.process.dot").read_text()

    bad = root / "bad"
    errors = run("-o", bad, "examples/invalid.spo", "examples/lab2/invalid.spo", success=False)
    assert "syntax error" in errors
    assert ":2:5: CFG error: break outside loop" in errors
    assert ":3:7: CFG error: invalid assignment target" in errors
    assert not bad.exists()
    other = app / "lib.spo"
    other.write_text("foo(){}")
    assert "conflicting output" in run("-o", bad, lib, other, success=False)
    assert not bad.exists()
    assert "usage" in run("-o", success=False)
    assert "missing.spo" in run(root / "missing.spo", success=False)

print("PASS: multi-file CFG, DOT, call graph, paths and CLI diagnostics")
