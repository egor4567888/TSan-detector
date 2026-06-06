# Демонстрационные тесты детектора deadlock

Три программы, показывающие работу `sanitizer.so` на реальном многопоточном
коде. Санитайзер подключается через `LD_PRELOAD` и перехватывает вызовы
`pthread_mutex_lock/trylock/unlock`.

## Запуск

```bash
./run.sh
```

или
```bash
make -C ..          # собрать sanitizer.so
make all            # собрать примеры
LD_PRELOAD=../sanitizer.so ./02_two_mutex_deadlock
```

## Примеры

| Программа | Сценарий | Ожидание |
|-----------|----------|----------|
| `01_no_deadlock` | оба потока берут A, затем B | предупреждений нет |
| `02_two_mutex_deadlock` | один поток A→B, другой B→A | цикл из 2 мьютексов |
| `03_three_mutex_deadlock` | кольцо A→B, B→C, C→A | цикл из 3 мьютексов |


