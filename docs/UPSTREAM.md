# UPSTREAM — оригинальный VESC Tool

## 1. Репозиторий

| Параметр | Значение |
|---|---|
| URL | `https://github.com/vedderb/vesc_tool.git` |
| Ветка upstream по умолчанию | `master` |
| Лицензия | GPL-3.0-or-later |
| Автор | Benjamin Vedder и участники проекта VESC Tool |
| Сайт | https://vesc-project.com/ |
| Лицензия и политика товарного знака | см. `README.md` upstream и https://vesc-project.com/trademark_policies |

## 2. Текущее состояние в нашем проекте

- Оригинальные исходники подключены как Git-подмодуль `upstream/vesc_tool` (задача `SRC-001`).
- Закреплённый коммит: `7bd5d0e7377a0db66b9ac73acc1580681d564a3f` (ветка `master`, дата коммита 2026-12-18, `VT_VERSION=8.00`).
- Собственных подмодулей upstream нет (`git -C upstream/vesc_tool submodule status` пуст).
- Для CLI используются только не-GUI компоненты upstream: `packet.*`, `vbytearray.*`, `commands.*`, `configparam.*`, `configparams.*`, `datatypes.h`, `tcphub.h`, `lzokay`, XML-метаданные `res/config/*` (без иконок и прочих ресурсов). GUI-зависимости отключены патчами из `patches/upstream/` (см. раздел 2.1), которые применяются к копиям в сборочном каталоге; сам подмодуль не изменяется.

### 2.1. Патчи к upstream

Патчи хранятся в `patches/upstream/` и применяются CMake к копиям исходников в `build/generated/upstream` (не к файлам подмодуля):

| Патч | Файлы | Причина |
|---|---|---|
| `0001-decouple-configparams-from-gui.patch` | `configparams.h`, `configparams.cpp`, `configparam.h` | Убрать `getEditor()`, `QImage` и включения виджетов `paramedit*`, чтобы использовать `ConfigParams` без `QtWidgets`. |
| `0002-decouple-datatypes-icon-from-theme.patch` | `datatypes.cpp` | Убрать зависимость `VescPackage::iconSrc()` от GUI-темы `Utility`; метод не используется CLI. |

Патчи не меняют протокол, формат XML и поведение сериализации конфигурации. При обновлении upstream их нужно перепроверить и при необходимости пересоздать.

## 3. Правила работы с upstream

1. Исходники подключаются как Git-подмодуль в `upstream/vesc_tool`.
2. Запрещено редактировать файлы внутри `upstream/vesc_tool` в основном репозитории.
3. Наш код общается с upstream через адаптер (`src/upstream_adapter`, `src/protocol`).
4. Если патч к upstream объективно необходим:
   - храните патч отдельно (например, `patches/upstream/NNNN-краткое-имя.patch`);
   - документируйте причину, влияние и порядок применения в `.ai/DECISIONS.md` и этом файле;
   - не смешивайте патч с обновлением upstream;
   - проверяйте, нельзя ли решить задачу адаптером без патча.
5. Сохраняйте лицензию, заголовки авторских прав и уведомления upstream.
6. Не копируйте бинарные файлы и крупные ресурсы upstream без необходимости.

## 4. Добавление upstream (задачи `SRC-001`…`SRC-003`)

Выполнять в ветке `dev`:

```bash
git switch dev
git pull --ff-only origin dev
git submodule add https://github.com/vedderb/vesc_tool.git upstream/vesc_tool
git -C upstream/vesc_tool status
git -C upstream/vesc_tool rev-parse HEAD
git add .gitmodules upstream/vesc_tool
git commit -m "chore: add upstream VESC Tool as submodule"
```

После этого:

1. Занести фактический хеш `HEAD` в таблицу раздела 6.
2. Проверить `.gitmodules` (URL и путь).
3. Если upstream содержит собственные подмодули — получить их (`git submodule update --init --recursive`) и зафиксировать в `docs/UPSTREAM.md` и `.ai/PROGRESS.md` (задача `SRC-002`).
4. Изучить структуру, лицензию и зависимости, обновить `docs/UPSTREAM.md` и `.ai/TASKS.md`.
5. Клонировать репозиторий с подмодулями для сборки: `git clone --recurse-submodules ...` или `git submodule update --init --recursive`.

Не фиксируйте в подмодуле «плавающий» `master`: при каждом обновлении должен быть указан конкретный коммит.

## 5. Обновление upstream

Обновление выполняется отдельной задачей и только после стабилизации текущего состояния:

1. `git -C upstream/vesc_tool fetch origin`
2. Просмотреть изменения: `git -C upstream/vesc_tool log --oneline HEAD..origin/master` и diff.
3. Переключить подмодуль на выбранный коммит и проверить `git status`.
4. Собрать CLI и прогнать все доступные тесты; при необходимости проверить на оборудовании.
5. Обновить `docs/UPSTREAM.md` (хеш, дата, изменения), `.ai/PROGRESS.md`, при необходимости `.ai/DECISIONS.md`.
6. Закоммитить новый gitlink подмодуля в `dev`.

Откат: вернуть подмодуль на предыдущий зафиксированный коммит и закоммитить изменение gitlink.

## 6. Зафиксированные версии

| Дата | Коммит upstream | Кто/задача | Примечание |
|---|---|---|---|
| 2026-12-18 | `7bd5d0e7377a0db66b9ac73acc1580681d564a3f` | `SRC-001`…`SRC-003` | VESC Tool 8.00, ветка `master`; собственных подмодулей нет |

## 7. Лицензия и товарные знаки

- VESC Tool распространяется под **GPL-3.0-or-later**. Наш проект лицензируется так же (`LICENSE`).
- Нужно сохранять существующие уведомления об авторских правах в портированных/используемых файлах и явно указывать, что проект изменён и основан на VESC Tool.
- **VESC®** — зарегистрированный товарный знак Benjamin Vedder. Нельзя использовать его как часть названия продукта, домена или репозитория релиза так, чтобы создавалось впечатление официального продукта.
- Рабочее имя исполняемого файла — `motor-cli`; в описании совместимости используйте фактические формулировки вида «совместим с VESC® Software», не называя проект официальным или одобренным.
- Не используйте логотипы и иконки VESC Tool. Иконки/ресурсы upstream не копировать в наш CLI.
- Название репозитория `vesc-tools-ai` выбрано владельцем; перед публикацией бинарных сборок необходимо проверить соблюдение политики товарного знака и при необходимости переименовать продукт/репозиторий. Это не является юридической консультацией.
- В разделе «О программе»/README следует указать: основано на VESC® Tool, авторские права Benjamin Vedder и участников, ссылку на исходный репозиторий и хеш upstream, лицензию GPL и отказ от гарантий, а также отсутствие аффилированности с VESC Project.

## 8. Полезные ориентиры в исходниках

| Область | Ожидаемые файлы/каталоги upstream |
|---|---|
| Пакеты и сериализация | `packet.*`, `vbytearray.*` |
| Команды протокола | `commands.*` |
| Интерфейс контроллера | `vescinterface.*` |
| Конфигурация | `configparams.*`, XML-описания |
| Типы данных | `datatypes.*` |
| Утилиты | `utility.*` |
| Виртуальное устройство/тесты | `virtualvesc.*` и связанные файлы (GUI-зависимы, в CLI не включены) |
| Метаданные прошивок | `res/config/<major.minor>/parameters_mcconf.xml`, `parameters_appconf.xml`, `info.xml` |
| Сборка upstream | `vesc_tool.pro`, `install_win64_toolchain.sh`, `build_win64.sh` |
| Существующий CLI в `main.cpp` | аргументы `--getMcConf`, `--setMcConf`, `--getAppConf`, `--setAppConf`, `--getCustomConf`, `--setCustomConf`, `--vescPort`, `--canFwd`, `--queryDeviceFwParams`, `--bridgeAppData` и др. |

Существующие CLI-аргументы upstream — полезный источник понимания поведения, но наш контракт (`docs/CLI.md`) самостоятелен и должен возвращать JSON.
