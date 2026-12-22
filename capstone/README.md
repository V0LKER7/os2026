Сборка и запуск из корня репозитория

Требуются компилятор C++17 и POSIX (macOS или Linux). Сторонних библиотек нет.

```sh
make capstone
.build/capstone/scheduler capstone/examples/parallel.yaml 2
```

Шаблон запуска

```sh
.build/capstone/scheduler <config.yaml> <max_jobs>
```

Примеры запуска

```sh
.build/capstone/scheduler capstone/examples/parallel.yaml 1
.build/capstone/scheduler capstone/examples/parallel.yaml 2
.build/capstone/scheduler capstone/examples/failure.yaml 2
.build/capstone/scheduler capstone/examples/cycle.yaml 2
.build/capstone/scheduler capstone/examples/disconnected.yaml 2
.build/capstone/scheduler capstone/examples/block.yaml 2
.build/capstone/scheduler capstone/examples/unknown.yaml 2
```


## Формат конфигурации

Один корневой ключ jobs. Внутри — идентификаторы (латиница, цифры, дефис, подчёркивание), поле command и необязательный список depends_on. Отступы — пробелами. Поддерживаются комментарии, простые значения и значения в одинарных или двойных кавычках; список зависимостей задаётся как [a, b] или в виде вложенных строк - a. Пустой список — []. Для двойных кавычек доступны экранирования n, r, t, кавычки и обратной косой черты.

Это подмножество YAML для данной схемы, не универсальный парсер. Многострочные YAML-скаляры, теги, якоря и отдельные документы не поддерживаются. Передавайте только доверенные команды: они выполняются через /bin/sh -c. При ошибке останавливаются процессы, оставшиеся в группах активных задач.
