# ЛР3. Порядок показа на защите

**Вариант 17** задаёт статическую типизацию, трёхадресные операции и два банка памяти. Грамматика осталась от варианта 1. Точка входа — `int main()`. Все команды ниже выполняются из корня проекта.

## 1. Собери генератор и открой пример в VS Code

В терминале Ubuntu (WSL) выполни

```bash
make -j4 lab3 lab3-graphs
```

Открой [basic.spo](../examples/lab3/basic.spo). Начни с выражения `sum(2, 3 * 4)`. Второй аргумент равен 12, результат вызова равен 14. Поэтому `x == 14` выбирает вывод символа `A`.

На примере `3 * 4` покажи три разных свойства. Вид узла — `NODE_OPERATION`, операция — `OP_MUL`, тип результата — `int`. Оба числа — листья `NODE_LITERAL`. В [linear.c](../src/linear.c) функция `expression_code` загружает их значения, затем для `OP_MUL` выбирает команду `mul`.

| Что открыть | Что показать |
|---|---|
| [CFG main](../build/linux/lab3/graphs/basic/basic.main.svg) | Из B2 идут стрелки к B3 и B4. Обе ветви сходятся в B5. |
| [Операции до типизации](../build/linux/lab3/graphs/basic/before.svg) | В B1 второй аргумент вызова — поддерево умножения. |
| [После типизации](../build/linux/lab3/graphs/basic/after.svg) | У `*` тип `int`, у `==` тип `bool`. Структура дерева сохранилась. |
| [Листинг](../build/linux/lab3/basic.asm) | В `B1_main` найди `mul` и `call fn_sum`. В `B2_main` найди `eq`, `jnz` и `jmp`. |
| [Определение ВМ](../vm/spo17.target.pdsl) | Покажи `registers`, `ram`, `stk`, кодировку `add` и её мнемонику. |

Для проверки ошибки запусти

```bash
build/linux/spo-cfg --asm build/linux/error.asm examples/lab3/invalid.spo
```

В [invalid.spo](../examples/lab3/invalid.spo) переменная `ready` имеет тип `bool`, а выражение справа имеет тип `int`. Генератор сообщает `incompatible assignment to ready` до открытия выходного файла.

## 2. Запусти на сервере

В **PowerShell в Windows** из того же каталога выполни

```powershell
./tools/remote.ps1 -Interactive
```

Этот вариант работает и после `make clean`. Скрипт вызывает `make lab3-example` в Ubuntu, затем передаёт полученный листинг и описание ВМ клиенту RemoteTasks. Для сборки ещё и графов из PowerShell используй `wsl.exe -d Ubuntu -- make -j4 lab3 lab3-graphs`.

Чтобы запустить конкретный готовый листинг без локальной пересборки, укажи его явно. Для MSYS2 UCRT64 замени `build/linux` на `build/windows`.

```powershell
./tools/remote.ps1 -Listing build/linux/lab3/calculator.asm -Interactive
```

Введи одно выражение, например `-17 * 12`, и нажми Enter. Результат равен `-204`. После вывода программа завершается. Для следующего выражения можно пропустить повторную сборку модуля

```powershell
./tools/remote.ps1 -Listing build/linux/lab3/calculator.asm -Reuse -Interactive
```

Скрипт сверяет содержимое листинга и описания ВМ. После их изменения убери `-Reuse`. Если соединение временно оборвалось, повтори команду. Сообщение об ошибке TLS не требует отключать проверку сертификатов.

Для воспроизводимого показа с файлом ввода и трассой

```powershell
./tools/remote.ps1 -Listing build/linux/lab3/calculator.asm -InputFile examples/lab3/calculator.in -Trace
```

Сравни [ввод](../examples/lab3/calculator.in), [вывод](../build/lab3/calculator/stdout.txt) и [трассу](../build/lab3/calculator/trace.txt). Найди в трассе `rb`, `div`, `wb` и последний `hlt`. Убедись, что после возврата из `main` указатель `sp` снова равен нулю.

### Если проект открыт в WSL

В терминале WSL можно сразу вызвать PowerShell Windows, если `pwsh.exe` доступен в PATH

```bash
pwsh.exe -NoProfile -File tools/remote.ps1 -Listing build/linux/lab3/calculator.asm -Interactive
```

### Первая настройка на другой машине

Скачай `RemoteTasks.zip` из папки `tools` [учебных материалов](https://disk.yandex.ru/d/SnYX_8JOooAz8Q). В Windows открой PowerShell 7 и выполни

```powershell
Expand-Archive -LiteralPath "$HOME/Downloads/RemoteTasks.zip" -DestinationPath "$env:LOCALAPPDATA/SPO-Lab3/RemoteTasks"
pwsh -NoProfile -STA -File tools/remote-login.ps1
./tools/remote.ps1 -Info Assemble
./tools/remote.ps1 -Info ExecuteBinaryWithInteractiveInput
```

Окно входа сохраняет логин и пароль в зашифрованном профиле `%LOCALAPPDATA%\SPO-Lab3\RemoteTasks.xml` текущего пользователя Windows. Повторный запуск формы позволяет сменить данные. Можно использовать переменные окружения `Portable_RemoteTasks_Manager_Login` и `Portable_RemoteTasks_Manager_Password`. Не записывай их значения в исходники, конфигурацию VS Code или команды Git.

Клиент и профиль лежат вне `build`. Команда `make clean` удаляет локальные листинги и бинарные модули. Для первого запуска после очистки опусти `-Reuse`. Для клиента в другом каталоге передай `-Manager` с путём к `Portable.RemoteTasks.Manager.exe`. Рядом с ним должен находиться `ssl-cfg.yaml`.

## 3. Подставь свой пример

Открой [own.spo](../examples/lab3/own.spo). Здесь вместо `3 * 4` из первого примера вычисляется `3 * 5`. Сумма равна 17, поэтому ветка `else` выведет `?`. Замени множитель 5 на 4 и повтори запуск, чтобы получить `A`.

```bash
make lab3-example INPUT=examples/lab3/own.spo
make lab3-graphs INPUT=examples/lab3/own.spo
```

В PowerShell запусти собранный листинг. Файл `echo.in` служит входом для тестовой задачи, этот пример из него ничего не читает.

```powershell
./tools/remote.ps1 -Listing build/linux/lab3/own.asm -InputFile vm/echo.in
```

## 4. Разбери код по шагам

В режиме VS Code **WSL: Ubuntu** поставь точки останова в [linear.c](../src/linear.c). Выбери вкладку `basic.spo` и конфигурацию **ЛР3 — генератор для текущего .spo (WSL / GDB)**, нажми F5. Результат появится в `build/linux/debug.asm`.

| Точка | Выражение Watch | Что видно |
|---|---|---|
| `check_signature` после получения `sig` | `sig->count` | Два параметра у `sum` |
| `function_code` внутри обхода блоков | `b->block`, `b->frame` | Номер блока и байты кадра. У `sum` кадр занимает 12 байт |
| `expression_code` после определения `kind` | `kind`, `text` | `OP_MUL` и `*` для умножения |
| `emit` в [linear_image.c](../src/linear_image.c) | `name`, `a`, `b`, `c` | Мнемоника и адреса операндов |

Здесь GDB отлаживает сам компилятор на C. Выполнение инструкций учебной ВМ проверяется отдельно через RemoteTasks и файл трассы.

## 5. Короткие ответы

**Почему код трёхадресный?** В `add r0, r1, r0` результат помещается в первый регистр, два других операнда задают источники. Адрес результата может совпадать с одним из источников.

**Зачем стек?** На время вычисления правого поддерева в стеке сохраняется левое значение. При вызове функции там же хранятся аргументы, адрес возврата, предыдущий `fp` и локальные данные.

**Как завершается цикл?** Условие даёт переход в тело и переход к продолжению. Для `break` цель уже вычислена в ЛР2. Генератор берёт её из `cfg_block_next`.

**Почему нет обычной топологической сортировки?** Цикл содержит обратную дугу. Мы используем обратный порядок завершения DFS из ЛР2 и явные переходы по меткам. На ациклическом графе этот порядок топологический.

**Где результат функции?** В грамматике варианта 1 нет `return`. Принято соглашение о присваивании имени функции. Например, `sum = a + b;` записывает результат в нулевой слот кадра. Перед выходом он загружается в `r0`.

**Как из двух байтов получается 17?** Программа читает символы `'1'` и `'7'`. Накопитель меняется по правилу `x = x * 10 + (c - '0')`. Для отрицательных чисел отдельно учитывается знак. Низкоуровневые `rb` и `wb` работают со скрытыми восьмибитными регистрами.

**Как проверить без сети?** Запусти `make verify` и `make strict`. Локальный тест выполняет листинги на эталонной модели. Реальную сборку `.ptptb` и запуск на сервере показывай по сохранённой трассе либо в интерактивном режиме.
