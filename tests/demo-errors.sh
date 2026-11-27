#!/bin/sh
set -eu

# На защите можно показать сообщения об ошибках и ненулевой код выхода.
binary=$1
outdir=$2
mkdir -p "$outdir"

count=0
for source in examples/defense/invalid/*.spo; do
    name=$(basename "$source" .spo)
    target="$outdir/$name.dot"
    rm -f "$target"
    printf '\nНеверный пример: %s\n' "$source"
    if "$binary" "$source" "$target"; then
        echo "FAIL: неверный пример был принят" >&2
        exit 1
    fi
    if [ -e "$target" ]; then
        echo "FAIL: для ошибочного ввода создан DOT" >&2
        exit 1
    fi
    count=$((count + 1))
done
printf '\nOK: %s примера отклонены с сообщениями об ошибках.\n' "$count"
