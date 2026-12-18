# KNOWN_ISSUES — известные проблемы и ограничения

Обновлять при обнаружении проблем, блокеров и существенных ограничений. Severity: `critical`, `high`, `medium`, `low`, `info`.

| ID | Severity | Статус | Описание | Влияние | Обход/следующее действие |
|---|---|---|---|---|---|
| KI-001 | — | resolved | Исходники upstream подключены как подмодуль на коммите `7bd5d0e7377a0db66b9ac73acc1580681d564a3f` | — | — |
| KI-002 | — | resolved | Сборочное окружение установлено локально: clang 18/20, lld, xwin SDK 10.0.22621, CMake 3.31.6, Ninja, Qt 6.12.0 host и win64 | — | — |
| KI-003 | medium | open | Контракт CLI/JSON не проверен на соответствие реальным данным upstream | Возможны уточнения полей/типов | Уточнить в `DIAG-*`, `CONF-*`, `ARCH-*`; обновлять `docs/CLI.md`, `docs/JSON_API.md`, `schemas/` |
| KI-004 | — | resolved | Формат XML/метаданных `ConfigParams` изучен и покрыт тестами roundtrip/валидации | — | — |
| KI-005 | low | open | Команда и аргументы `motor-cli` — рабочее название/контракт | Возможны изменения до v1.0 | Фиксировать изменения в `DECISIONS.md` и документации |
| KI-006 | medium | open | Нет проверки на физическом оборудовании | Неизвестна реальная совместимость и поведение на прошивках | `TEST-005`, `TEST-010`, ручные проверки по `docs/TESTING.md` |
| KI-007 | low | open | Платформа MVP ограничена Windows x64 | На других ОС сборка не гарантируется | Не менять платформу без решения владельца; Linux — пост-MVP |
| KI-008 | low | open | Название репозитория содержит `vesc`; политика товарного знака ограничивает имена релизов | Нельзя публиковать бинарные сборки как официальный VESC Tool | См. `docs/UPSTREAM.md`; проверить название перед распространением бинарников |
| KI-009 | low | open | Нет CI | Автоматические проверки не запускаются на каждый push | Настроить в рамках `BUILD-*`/`TEST-*`; при отсутствии доступа зафиксировать |
| KI-010 | — | resolved | Код, upstream, сборка и тесты добавлены | — | — |

| KI-011 | high | blocked | В окружении нет runtime DLL Windows: `icuuc.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll` | `motor-cli.exe` собран, но не запустится на чистой Windows без этих DLL; переносимая сборка `BUILD-008` не завершена | `scripts/package-win64.sh` собирает каталог и сообщает отсутствующие DLL; добавить DLL из Qt/VC++ Redistributable или установить Qt/VS Build Tools на Windows и повторить упаковку |
| KI-012 | high | blocked | Нет физического контроллера и Windows-хоста для запуска `.exe` | Не проверены реальный обмен по USB/UART, CAN, custom-конфигурация и совместимость с прошивками на оборудовании (`TEST-005`, `TEST-010`) | Проверить на Windows с контроллером по `docs/TESTING.md`; до этого считать hardware-тесты заблокированными |
| KI-013 | medium | open | Restore нескольких секций не атомарен | При ошибке записи второй секции первая остаётся изменённой; автоматический backup создан, но откат не выполняется | Выполнять restore по одной секции `--sections` или повторить restore из автоматической копии вручную после устранения причины |
| KI-014 | medium | open | Custom Configuration не проверена на реальном устройстве | Метаданные загружаются через `COMM_GET_CUSTOM_CONFIG_XML`, чтение/запись через custom-команды; fake-тесты не покрывают custom (у fake `customConfigNum=0`) | Проверить на прошивке с `customConfigNum>0`; при отсутствии поддержки ожидается `UNSUPPORTED_FIRMWARE`/`INVALID_CONFIGURATION` |
| KI-015 | info | open | Нативная Windows-сборка PowerShell-скриптами не запускалась | Скрипты `scripts/build.ps1`/`test.ps1` подготовлены, но проверены только Linux-сборка и кросс-сборка `.exe` | Запустить на Windows с Qt `msvc2022_64` и Visual Studio Build Tools |
| KI-016 | low | closed | Схемы аргументов CLI | Закрыто в `AI-003`: `schema <cmd>` содержит объект `arguments` (позиционные аргументы, опции, `required_options`, `variants`), схемы в `schemas/` перегенерированы, контракт описан в `docs/JSON_API.md`/`docs/CLI.md` | — |
| KI-017 | medium | open | Локальная Git-история требует внешний `git`; на Windows/оборудовании не проверялась | Без `git` в `PATH` команды с обращением к устройству завершатся `INTERNAL_ERROR` до подключения; сценарий `history` не проверен на Windows-хосте и реальном контроллере (`TEST-015`) | Убедиться в наличии `git` на целевом Windows-хосте; проверить `history init/snapshot/log/verify/restore` по `docs/GIT_HISTORY.md` и закрыть `TEST-015` |

## Шаблон для новой записи

```markdown
| KI-NNN | high/medium/low/info | open/blocked/resolved | Краткое описание | Влияние | Что делать / где отслеживается |
```
