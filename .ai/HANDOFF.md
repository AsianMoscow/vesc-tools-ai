# HANDOFF — передача работы следующему агенту

> Дата передачи: 2026-12-22.
> Проект: `vesc-tools-ai`. Репозиторий: `https://github.com/AsianMoscow/vesc-tools-ai` (публичный).
> Ветка разработки: `dev`. Стабильная ветка: `main`.
> Состояние: результат опубликован в `main` из `dev` (коммит с документацией и атомарными задачами).

## 1. Где мы остановились

- MVP реализован: закреплён upstream, CLI `motor-cli` (30 команд, JSON/JSONL), адаптер, конфигурация с backup/restore/diff/журналом, диагностика и `monitor` (включая ADC1/ADC2), тесты, схемы, скрипты и документация.
- Локальная офлайн Git-история: `HistoryService`, 10 команд `history`, ветки `device/<uuid>/<section>`, обязательные BEFORE/AFTER-коммиты, подробные сообщения, `EXTERNAL_CHANGE`, `history restore`. Требуется `git` в `PATH`.
- Документация: `README.md` — англоязычный основной, `README.ru.md` — русская версия, взаимные ссылки.
- Задачи: исходных 130 (done 125, in_progress 1, blocked 4) + 108 атомарных (done 24, todo 84). Всего 238: done 149, todo 84, in_progress 1, blocked 4.
- Атомарные задачи: `.ai/tasks/INDEX.md` и 108 YAML-карточек; чек-листы в `.ai/checklists/`; промпты в `.ai/prompts/`.
- Проверено на Linux (2026-12-22): `bash scripts/test.sh` → **checks=188 failures=0**.
- Проверено на Windows 11 (2026-12-19): нативная сборка MSVC 14.44 + Qt 6.12.0 `msvc2022_64`, `scripts/build.ps1`/`scripts/test.ps1`, `ctest`, упаковка `dist/motor-cli-win64`, `motor-cli-tests.exe` — 125 проверок, 0 ошибок.
- Проверено на реальном контроллере 75/100 V2 FW 6.06 (2026-12-22): USB-диагностика, `status`/`monitor` ADC1/ADC2, чтение/запись конфигурации (газ/тормоз/рекуперация/лимиты), auto-backup, BEFORE-коммиты, `history log`/`history verify`. Ходовые испытания и проверка температуры мотора не завершены.

## 2. Окружение текущего сервера

- Локальный инструментарий (без root) в `/home/opencode/toolchain`: `llvm` (clang 18), `llvm20` (clang 20), `xwin` (Windows SDK 10.0.22621 + CRT), `qt-host` (Qt 6.12.0 linux_gcc_64 + qtserialport), `qt-win-tmp` (Qt 6.12.0 win64_msvc2022_64 + qtserialport), `cmake`, `tools/ninja`, `sysroot`.
- Репозиторий: `/opt/projects/vesc-tools-ai`; резервная исходная копия — `/opt/projects/vesc-tools-ai.root-orig` (не трогать).
- Windows-хост: Git 2.55, VS Build Tools 2022 (MSVC 14.44.35207, SDK 10.0.26100), CMake 4.4.4, Ninja 1.13.2, Qt 6.12.0 `msvc2022_64` + Qt Serial Port в `C:\Qt\6.12.0\msvc2022_64`.

## 3. Как проверить

```bash
cd /opt/projects/vesc-tools-ai
git status
git log --oneline -5
bash scripts/test.sh                    # Linux: сборка + 188 проверок
bash scripts/cross-build-win64.sh       # опционально: build-win/bin/motor-cli.exe
```

```powershell
.\scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
```

## 4. Ближайшие шаги

1. Прочитать `.ai/tasks/INDEX.md`, взять первую P0-задачу без оборудования: `DIAG-101` (источник температуры в upstream) или `CONN-101` (CAN discovery в upstream).
2. P0-цепочка температуры: `DIAG-101`…`DIAG-104` без оборудования, затем `DIAG-105`…`DIAG-110` с контроллером/VESC Tool.
3. CAN: `CONN-101`…`CONN-110` без оборудования, `CONN-111`…`CONN-113` с CAN-стендом.
4. Аппаратные атомы: `TEST-101`…`TEST-120` (`TEST-005`), `TEST-201`…`TEST-215` (`TEST-016`), `CONF-101`…`CONF-112` (`CONF-003`), `TEST-301`…`TEST-316` (`TEST-010`). Уже подтверждены `TEST-205`, `TEST-208`.
5. `--apply`, `config restore --apply`, `history restore --apply` — только с явного разрешения владельца в текущей задаче; сначала `--dry-run`.
6. При изменениях контракта обновлять `docs/CLI.md`, `docs/JSON_API.md`, `Schema::argumentsFor()` и перегенерировать `schemas/`.

## 5. Важные ограничения (не нарушать)

- Не выдумывать протокол, параметры, диапазоны и поведение прошивки — только upstream, XML-метаданные и проверенные тесты.
- Не менять `upstream/vesc_tool`; отклонения — только патчи в `patches/upstream/` с документированием в `docs/UPSTREAM.md` и `.ai/DECISIONS.md`.
- Запись в контроллер — только `--apply`; AI-агент применяет изменения только с явного разрешения владельца в текущей задаче. При `TIMEOUT`/`CONNECTION_FAILED`/`VERIFICATION_FAILED` автоповтор запрещён.
- Не реализовывать функции вне MVP (GUI, управление мотором, прошивки, LispBM, BMS, Bluetooth, MCP, встроенный AI).
- Не коммитить `build-*`, `dist`, runtime-копии/журналы, секреты и локальный репозиторий истории. Работать в `dev`, обновлять `.ai/*`, коммитить и пушить в `origin/dev`; `main` — только по согласованию/при публикации.
- Обязательные Git-коммиты истории (`BEFORE`/`AFTER`) и подробные сообщения — правила в `AGENTS.md` (раздел 12), `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`; не отключать историю.
