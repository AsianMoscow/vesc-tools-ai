# Сценарий: диагностика без изменения устройства

```bash
# 1. Какие порты доступны (устройство не открывается)
motor-cli ports --compact

# 2. Найти контроллер (если --port не указан — перебор доступных портов)
motor-cli scan --compact
motor-cli info --port /dev/ttyACM0 --compact

# 3. Диагностика и ошибки
motor-cli status --port /dev/ttyACM0 --compact
motor-cli diagnostics --port /dev/ttyACM0 --compact
motor-cli faults --port /dev/ttyACM0 --compact

# 4. Короткий поток телеметрии: 5 сэмплов с интервалом 200 мс
motor-cli monitor --port /dev/ttyACM0 --interval 200 --count 5 --compact

# 5. Сохранить поток в файл (stdout остаётся JSONL)
motor-cli monitor --port /dev/ttyACM0 --duration 2 --output telemetry.jsonl --compact
```

На Windows порт указывается как `COM5` и т.п. При `ok: false` агент сообщает владельцу код и `message`/`details`, не пытаясь угадать причину. При `TIMEOUT`/`CONNECTION_FAILED` повторное чтение допустимо только как новая команда после проверки подключения.
