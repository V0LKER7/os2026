Сборка и запуск из корня репозитория

```sh
make lab4
.build/04/linked < 04/examples/linked.txt
.build/04/runtime < 04/examples/runtime.txt
```

Интерактивный запуск

```sh
.build/04/linked
.build/04/runtime
```

Команды ввода:
- `1 a b` — количество простых чисел на `[a, b]`
- `2 a b` — НОД чисел `a` и `b`
- `0` — переключение реализации (только для `runtime`)
