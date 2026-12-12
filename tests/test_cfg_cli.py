"""Проверка CLI второй лабораторной в отдельном временном каталоге."""
from pathlib import Path
import subprocess
import sys
import tempfile


def run(*args, success=True):
    result = subprocess.run([sys.argv[1], *args], capture_output=True, text=True)
    assert result.returncode == (0 if success else 1), result.stderr
    assert not result.stdout
    if success:
        assert not result.stderr, result.stderr
    return result.stderr


def dump(*files):
    result = subprocess.run([sys.argv[1], "--dump", *files], capture_output=True,
                            text=True, encoding="utf-8", timeout=10)
    assert result.returncode == 0 and not result.stderr, result.stderr
    return result.stdout


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    linear = root / "linear.spo"
    linear.write_text("int sum(int a, int b); main(){ int x = 2 + 3 * 4; sum(x, x); }")
    text = dump(linear, "examples/lab2/flow.spo")
    assert list(root.iterdir()) == [linear]
    assert "int sum(int a, int b)  [prototype]" in text
    assert "B0 ENTRY -> B1\n  B1 BASIC -> B2\n    OP_SEQUENCE" in text
    assert ("OP_BINARY +\n"
            "            OP_INTEGER 2\n"
            "            OP_BINARY *\n"
            "              OP_INTEGER 3\n"
            "              OP_INTEGER 4") in text
    assert "OP_CALL\n        OP_IDENTIFIER sum" in text
    choose, countdown = text.split("countdown(int x)")
    assert "B1 CONDITION  true -> B2  false -> B3" in choose
    assert "B2 BASIC -> B4" in choose and "B3 BASIC -> B4" in choose
    countdown, repeat = countdown.split("repeat(int x)")
    assert "B2 BASIC -> B1" in countdown
    assert "B2 CONDITION  true -> B1  false -> B3" in repeat
    assert "usage" in run("--dump", success=False)
    assert "break outside loop" in run("--dump", "examples/lab2/invalid.spo", success=False)

    # В примере Pastebin break и continue переданы как строки.
    sample = "examples/lab2/pastebin.spo"
    text = dump(sample)
    assert 'OP_STRING "break"' in text and 'OP_STRING "continue"' in text
    assert "OP_BREAK" not in text
    assert text.count(" CONDITION ") == 19
    assert "OP_ASSIGN =" in text and "OP_BINARY +" in text
    graphs = root / "pastebin"
    run("-o", graphs, sample)
    calls = (graphs / "calls.dot").read_text()
    for callee in ("printf", "x", "y", "z"):
        assert f'"main" -> "{callee}"' in calls
    assert "break" not in calls and "continue" not in calls

    lib = root / "lib.spo"
    lib.write_text("int foo(n); int foo(n){ if(n) foo(n-1); "
                   "while(n){ if(n) break; else break; unreachable(); } }")
    app = root / "my app"
    app.mkdir()
    main = app / "program.spo"
    main.write_text(r'main(){ if (ready()) foo(bar(1)); log("a\"b"); }')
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
