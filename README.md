# Лабораторные работы по операционным системам

Вариант 16 для ЛР 1-4, вариант 32 для КП (оценка 4).

В папках 01, 02, 03, 04 и capstone находятся исходники. В папке `reports` находятся PDF для сдачи и редактируемые DOCX.

## Сборка и запуск

Требуются POSIX-система (macOS или Linux), make, компиляторы C и C++17. Сторонние библиотеки не нужны.

Сборка всех работ из корня репозитория (артефакты попадают в `.build/`):

```sh
make
```

Отдельная сборка: `make lab1`, `make lab2`, `make lab3`, `make lab4`, `make capstone`.

## ЛР 1

```sh
make lab1
(cd .build/01 && ./parent)
```

## ЛР 2

```sh
make lab2
.build/02/mc 5 1000000 -t 4
```

## ЛР 3

```sh
make lab3
(cd .build/03 && ./parent)
```

## ЛР 4

```sh
make lab4
.build/04/linked < 04/examples/linked.txt
.build/04/runtime < 04/examples/runtime.txt
```

## Курсовой проект

```sh
make capstone
.build/capstone/scheduler capstone/examples/parallel.yaml 2
```
