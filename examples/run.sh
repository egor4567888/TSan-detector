#!/usr/bin/env bash
#
# Собирает sanitizer.so и демонстрационные программы, затем запускает каждую
# под санитайзером (LD_PRELOAD=../sanitizer.so) и печатает её вывод.
#
# Ожидаемый результат:
#   01_no_deadlock           — без предупреждений;
#   02_two_mutex_deadlock    — отчёт о цикле из 2 мьютексов;
#   03_three_mutex_deadlock  — отчёт о цикле из 3 мьютексов.

set -euo pipefail

cd "$(dirname "$0")"

echo ">>> Сборка sanitizer.so"
make -C .. >/dev/null

echo ">>> Сборка примеров"
make all >/dev/null

SANITIZER="../sanitizer.so"
EXAMPLES=(01_no_deadlock 02_two_mutex_deadlock 03_three_mutex_deadlock)

for ex in "${EXAMPLES[@]}"; do
  echo
  echo "======================================================================"
  echo ">>> Запуск: LD_PRELOAD=$SANITIZER ./$ex"
  echo "======================================================================"
  LD_PRELOAD="$SANITIZER" "./$ex"
done

echo
echo ">>> Готово."
