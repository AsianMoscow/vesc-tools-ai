# Сценарий: безопасное изменение настройки

> Агент **не выполняет** команды с `--apply` и `config restore --apply` без явного разрешения владельца в текущей задаче.

```bash
# 1. Найти параметр и его метаданные
motor-cli config list motor --port /dev/ttyACM0 --compact
motor-cli config describe motor l_current_max --port /dev/ttyACM0 --compact

# 2. Предварительный просмотр (dry-run по умолчанию, контроллер не изменяется)
motor-cli config set motor l_current_max 25.0 --port /dev/ttyACM0 --compact

# 3. Пакетное изменение из файла параметров (также dry-run)
motor-cli config set motor --params-file changes.json --port /dev/ttyACM0 --compact

# 4. Резервная копия перед изменением
motor-cli config backup --sections motor --output motor-before.json --port /dev/ttyACM0 --compact

# 5. Только после разрешения владельца — применение (с автоматической копией и проверкой)
motor-cli config set motor l_current_max 25.0 --apply --port /dev/ttyACM0 --compact

# 6. Проверка/откат из резервной копии
motor-cli config diff --against motor-before.json --sections motor --port /dev/ttyACM0 --compact
motor-cli config restore --from motor-before.json --sections motor --dry-run --port /dev/ttyACM0 --compact
# применение отката — также только с --apply и разрешения владельца
motor-cli config restore --from motor-before.json --sections motor --apply --port /dev/ttyACM0 --compact
```

Файл `changes.json` — непустой JSON-объект: `{ "l_current_max": 25.0, "l_in_current_max": 20.0 }`.

При `TIMEOUT` или `CONNECTION_FAILED` во время `--apply` агент **не повторяет** запись автоматически: результат неоднозначен. Нужно сообщить владельцу, проверить состояние чтением и при необходимости восстановить копию вручную после устранения причины.
