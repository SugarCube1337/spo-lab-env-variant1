# СПО — лабораторные работы №1–3

## Лабораторная №3. Линейный код, вариант 17

[Как показать на защите](docs/defense-lab3.md) · [Устройство генератора и результаты](docs/lab3.md) · [Калькулятор](examples/lab3/calculator.spo) · [ВМ spo17](vm/spo17.target.pdsl)

Из корня проекта в PowerShell после [настройки клиента](docs/defense-lab3.md#первая-настройка-на-другой-машине) запусти калькулятор одной командой

```powershell
./tools/remote.ps1 -Interactive
```

Скрипт собирает листинг через Ubuntu в WSL и запускает его через RemoteTasks. Введи `17 + 25` и нажми Enter. Калькулятор выведет `42`. Для повторного запуска того же бинарного модуля добавь `-Reuse`.

Для сборки обоих примеров и графов из PowerShell выполни

```powershell
wsl.exe -d Ubuntu -- make -j4 lab3 lab3-graphs
```

В терминале Ubuntu та же команда начинается с `make`. В [MSYS2 UCRT64](docs/windows.md) результаты лежат в `build/windows/lab3`. Для запуска уже собранного листинга передай `-Listing` с его путём.

Работы №1 и №2 используют грамматику варианта 1. Статическая проверка типов включается в режимах `--asm` и `--typed` третьей работы.

## Лабораторная №2. Граф потока управления

[Шпаргалка для защиты](docs/defense-lab2.md) · [Разбор реализации](docs/lab2.md)

В терминале Ubuntu из корня проекта выполни

```bash
make -j4 lab2
make lab2-example
build/linux/spo-cfg --dump examples/basic.spo
```

Свой пример редактируй в [examples/lab2/own.spo](examples/lab2/own.spo).
Команда `make lab2-example` обновит [деревья операций](build/linux/cfg/custom/own/operations.svg),
[блоки в TXT](build/linux/cfg/custom/own/blocks.txt),
[граф main](build/linux/cfg/custom/own/own.main.svg) и [граф вызовов](build/linux/cfg/custom/own/calls.svg).
Для другого файла укажи `make lab2-example INPUT=examples/lab2/flow.spo`.
Адаптированный [пример Pastebin](examples/lab2/pastebin.spo) собирается командой `make lab2-pastebin`.

Режим `--dump` показывает сигнатуры, переходы и деревья операций в терминале.
Режим `--operations` выводит DOT с отдельным деревом для каждого блока с операциями.
Чтобы получить только картинку, выполни в WSL

```bash
build/linux/spo-cfg --operations examples/lab2/own.spo | dot -Tsvg -o build/linux/operations.svg
```

Сравни [дерево из первой работы](build/linux/basic.txt), [операции по блокам](build/linux/cfg/steps/basic.txt)
и [граф второй работы](build/linux/cfg/steps/basic.main.svg) для [basic.spo](examples/basic.spo).
Затем разбери [условие и два вида циклов](examples/lab2/flow.spo).
В конце открой [пример с break](examples/lab2/main.spo) и [его граф](build/linux/cfg/main.main.svg).
Подробный разбор, интерфейс модуля и результаты тестирования есть в [docs/lab2.md](docs/lab2.md).

Для своих файлов укажи каталог результатов и один или несколько исходников

```bash
build/linux/spo-cfg -o build/linux/my-graphs examples/lab2/main.spo examples/lab2/helpers.spo
dot -Tsvg build/linux/my-graphs/main.main.dot -o build/linux/my-graphs/main.main.svg
```

Без `-o` файлы DOT создаются рядом с исходниками. Для проверки ошибок запусти
`build/linux/spo-cfg examples/lab2/invalid.spo`. Общие тесты запускаются командой `make -j4 verify`.

## Лабораторная №1. Синтаксическое дерево

Парсер на **C + PackCC**: разбирает текст, строит AST и сохраняет его в Graphviz DOT. Сам код не выполняет.

## Сборка и проверка (WSL)

```bash
make -j4             # собрать парсер и анализатор CFG
make -j4 check       # тесты и деревья DOT/TXT/SVG
make memcheck        # проверка памяти (Valgrind)
```

Результаты `make check` находятся в `build/linux/`: `basic.*`, `extended.*` и `demo/*` (`.dot`, `.txt`, `.svg`).

## Свой пример

Создай файл `examples/own.spo`, например:

```c
int main() {
    int x = 2 + 3 * 4;
    x = (2 + 3) * 4;
}
```

```bash
make example INPUT=examples/own.spo OUTPUT=build/linux/own
cat build/linux/own.txt
```

Результаты: `build/linux/own.dot` (Graphviz), `own.txt` (дерево в терминале), `own.svg` (изображение). В VS Code можно открыть `.svg` или `.dot` через Graphviz Preview.

## Другие команды

```bash
make demo             # небольшие примеры с деревьями
make demo-errors      # примеры синтаксических ошибок
make visualize        # дерево basic.spo
make verify-windows   # проверка сборки в MSYS2 UCRT64 (Windows)
```

## Важно

- Правила языка и приоритеты операций: `grammar/language.peg`.
- API парсера: `include/parser.h`, `src/parser.c`; AST: `include/ast.h`.
- CLI `src/main.c` принимает **входной файл** и **выходной `.dot`** через аргументы, ошибки печатает в `stderr`. Сам модуль анализа ничего не печатает.
- Парсер проверяет **синтаксис**, а не смысл программы. `return` не добавлен, поскольку его нет в грамматике варианта.
- Не запускай `make clean` при каждом изменении: обычный `make` пересобирает только изменённые файлы.
