# HANDOFF — передача работы следующему агенту

> Дата передачи: 2026-12-18.
> Проект: `vesc-tools-ai`. Репозиторий: `https://github.com/AsianMoscow/vesc-tools-ai` (публичный).
> Рабочая ветка: `dev`. Стабильная ветка: `main`.

## 1. Где мы остановились

- MVP реализован: подмодуль upstream закреплён, CLI `motor-cli` (20 команд, JSON/JSONL), адаптер, конфигурация с backup/restore/diff/журналом, диагностика и `monitor`, тесты, схемы, скрипты и документация.
- Добавлена локальная офлайн Git-история конфигурации: `HistoryService`, 10 команд `history`, ветки `device/<uuid>/<section>`, обязательные `BEFORE`/`AFTER`-коммиты для каждого запроса к контроллеру, подробные русские сообщения, `EXTERNAL_CHANGE`, `history restore`. Требуется `git` в `PATH`.
- Задачи: **done — 117**, **todo — 2** (`AI-003`, `TEST-011`), **blocked — 6** (`BUILD-008`, `CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-015`).
- Проверено на Linux-хосте: `scripts/test.sh` → **100 проверок, 0 ошибок**, включая PTY-интеграцию реального CLI и Git-историю. Кросс-собран `build-win/bin/motor-cli.exe` (Windows x64 PE).
- На оборудовании и на Windows-хосте ничего не проверялось.

## 2. Окружение текущего сервера

- Локальный инструментарий (без root) в `/home/opencode/toolchain`: `llvm` (clang 18), `llvm20` (clang 20, нужен для Windows STL), `xwin` (Windows SDK 10.0.22621 + CRT), `qt-host` (Qt 6.12.0 linux_gcc_64 + qtserialport), `qt-win-tmp` (Qt 6.12.0 win64_msvc2022_64 + qtserialport), `cmake`, `tools/ninja`, `sysroot` (libstdc++-13-dev для clang 18).
- Репозиторий перенесён в `/opt/projects/vesc-tools-ai` (владелец `opencode`); резервная исходная копия — `/opt/projects/vesc-tools-ai.root-orig` (не трогать).
- Если окружение недоступно, следуйте `docs/BUILD.md`.

## 3. Как проверить

```bash
cd /opt/projects/vesc-tools-ai
git status
git log --oneline -5
bash scripts/test.sh                    # Linux: сборка + 100 проверок
# опционально, кросс-сборка exe:
bash scripts/cross-build-win64.sh       # build-win/bin/motor-cli.exe
```

## 4. Ближайшие шаги

1. **`AI-003`** — добавить машиночитаемую схему аргументов CLI (см. `KI-016`), не ломая API 1.0; обновить `schemas/`, `docs/JSON_API.md`, `docs/CLI.md`.
2. **`TEST-015`** — проверить Git-историю (`init/snapshot/log/verify/restore`) на Windows-хосте с `git` и реальном контроллере; обновить `docs/GIT_HISTORY.md` и закрыть `KI-017`.
3. Без оборудования расширить тесты: `PROTOCOL_ERROR`, `WRITE_FAILED`, `VERIFICATION_FAILED` через CLI/fake-транспорт; выполнить `TEST-011` по `docs/AI_GUIDE.md` и `examples/`.
4. **`BUILD-008`** — получить отсутствующие Windows DLL (`icuuc.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll`), повторить `scripts/package-win64.sh`, проверить `motor-cli.exe version/help/commands` на Windows; проверить `build.ps1`/`test.ps1` (`KI-011`, `KI-015`).
5. На реальном контроллере с соблюдением `docs/SAFETY.md`: `TEST-005`, `TEST-010`, `CONN-009`, `CONF-003`, `TEST-015` (Git-история); проверить наличие `git` на Windows-хосте и закрыть `KI-012`/`KI-014`/`KI-017`.

## 5. Важные ограничения (не нарушать)

- Не выдумывать протокол, параметры, диапазоны и поведение прошивки — только upstream, XML-метаданные и проверенные тесты.
- Не менять `upstream/vesc_tool`; все отклонения — только патчи в `patches/upstream/` с документированием в `docs/UPSTREAM.md` и `.ai/DECISIONS.md`.
- Запись в контроллер — только `--apply`; AI-агент применяет изменения только с явного разрешения владельца в текущей задаче. При `TIMEOUT`/`CONNECTION_FAILED` на записи автоповтор запрещён.
- Не реализовывать функции вне MVP (GUI, управление мотором, прошивки, LispBM, BMS, Bluetooth, MCP, встроенный AI).
- Не коммитить `build-*`, `dist`, runtime-копии/журналы, секреты и локальный репозиторий истории. Работать в `dev`, обновлять `.ai/*` и документацию, коммитить и пушить в `origin/dev`.
- Обязательные Git-коммиты истории (`BEFORE`/`AFTER`) и подробные сообщения — правила в `AGENTS.md` (раздел 12), `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`; не отключать историю.
