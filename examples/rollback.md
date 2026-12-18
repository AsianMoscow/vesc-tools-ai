# Сценарий: откат конфигурации через Git-историю

> Без `--apply` выполняется только предварительный просмотр. Применение отката — только с явного разрешения владельца.

```bash
# 1. Найти нужный снимок в ветке секции
motor-cli history log --uuid <uuid> motor --compact
motor-cli history show --commit <sha> --compact

# 2. Сравнить снимки между собой
motor-cli history diff --from <old-sha> --to <new-sha> --compact

# 3. Предварительный просмотр отката (dry-run по умолчанию)
motor-cli history restore --commit <old-sha> --port /dev/ttyACM0 --compact

# 4. Только после разрешения владельца — применить
motor-cli history restore --commit <old-sha> --apply --port /dev/ttyACM0 --compact

# 5. Проверить результат и убедиться, что создан новый AFTER-коммит
motor-cli history verify --compact
motor-cli history log --uuid <uuid> motor --compact
```

`history restore` проверяет UUID и совместимость прошивки, создаёт автоматическую резервную копию, выполняет контрольное чтение и фиксирует новые `BEFORE`/`AFTER` коммиты. При `TIMEOUT`/`CONNECTION_FAILED` на `--apply` автоматический повтор запрещён: сначала проверьте состояние чтением и при необходимости восстановите копию вручную.
