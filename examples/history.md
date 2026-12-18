# Сценарий: обязательная история запроса

```bash
# 1. Инициализировать локальный репозиторий истории (или он создастся сам)
motor-cli history init --compact

# 2. Любой запрос к устройству: указать request-id/request-text/reason
motor-cli status --port /dev/ttyACM0 \
  --request-id REQ-20261218-001 --request-text "Проверить состояние контроллера" \
  --reason "Плановая диагностика" --compact

# 3. Посмотреть ветки и журнал
motor-cli history devices --compact
motor-cli history branches --compact
motor-cli history log --uuid <uuid> motor --compact
motor-cli history log --branch device/<uuid>/app --compact

# 4. Изучить снимок, проверить целостность и экспортировать
motor-cli history show --commit <sha> --compact
motor-cli history verify --compact
motor-cli history export --commit <sha> --output snapshot.json --compact
```

Для `config set` и `config restore` `BEFORE`/`AFTER`-коммиты создаются автоматически; `request-id` можно не указывать, но рекомендуется передавать `--request-text` и `--reason`, чтобы сообщение коммита было содержательным.
