# HISTORY — чек-лист локальной Git-истории на реальном контроллере

Связанные задачи: `TEST-201`…`TEST-215`. Родитель: `TEST-016`, ограничение `KI-017`.

Требуется доступ к локальному репозиторию истории (Windows-хост или `--history-dir`) и `git` в `PATH`. Запись `--apply` (`TEST-215`) — только с явного разрешения владельца.

| ID | Проверка | Тип | Статус |
|---|---|---|---|
| TEST-201 | Структура локального репозитория истории | offline | todo |
| TEST-202 | `history snapshot` на контроллере | hardware | todo |
| TEST-203 | Ветка `device/<uuid>/motor` | offline | todo |
| TEST-204 | Ветка `device/<uuid>/app` | offline | todo |
| TEST-205 | Содержимое `history log` | offline | done (BEFORE/verify в TEST-005) |
| TEST-206 | `history show --commit` | offline | todo |
| TEST-207 | `history diff --from --to` | offline | todo |
| TEST-208 | `history verify` | offline | done (проверено в TEST-005) |
| TEST-209 | `history export --commit --output` | offline | todo |
| TEST-210 | `history restore --dry-run` | hardware | todo |
| TEST-211 | Группировка по `--request-id` | offline | todo |
| TEST-212 | Полнота сообщений `BEFORE` | offline | todo |
| TEST-213 | Полнота сообщений `AFTER` | offline | todo |
| TEST-214 | Соответствие `docs/COMMIT_FORMAT.md` | docs | todo |
| TEST-215 | `history restore --apply` | hardware + permission | todo |

Проверять:

- Ветки `device/<uuid>/<section>`, файлы `config.xml`, `config.json`, `device.json`, `request.json`, `checksums.json`.
- Отсутствие секретов/лишних локальных путей в коммитах и сообщениях.
- Обязательность `BEFORE` перед диагностикой/dry-run и наличие `AFTER` только после успешного `--apply`.
- Не публиковать локальный репозиторий истории и UUID без разрешения владельца.
