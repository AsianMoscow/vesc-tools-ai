# CUSTOM_CONFIG — чек-лист Custom Configuration

Связанные задачи: `CONF-101`…`CONF-112`. Родитель: `CONF-003`, ограничение `KI-014`.

| ID | Проверка | Тип | Статус |
|---|---|---|---|
| CONF-101 | Изучить механизм Custom Configuration в upstream | docs/code | todo |
| CONF-102 | Проверить определение `customConfigNum` | code | todo |
| CONF-103 | Проверить загрузку XML через `COMM_GET_CUSTOM_CONFIG_XML` | code | todo |
| CONF-104 | Проверить разбор XML | test | todo |
| CONF-105 | Проверить десериализацию значений | test | todo |
| CONF-106 | Проверить отсутствие custom-конфигураций | test | todo |
| CONF-107 | Добавить fake-устройство с custom-конфигурацией | test | todo |
| CONF-108 | Добавить тест повреждённых метаданных | test | todo |
| CONF-109 | Добавить тест неподдерживаемой конфигурации | test | todo |
| CONF-110 | Проверить чтение на прошивке с `customConfigNum > 0` | hardware | todo |
| CONF-111 | Сверить значения с VESC Tool | hardware/tool | todo |
| CONF-112 | Актуализировать документацию и ограничения | docs | todo |

Правила:

- Custom-секция не должна ломать обычные секции `motor`/`app` при `customConfigNum = 0`.
- На реальном устройстве не выполнять запись custom-параметров без явного разрешения владельца.
- Результаты фиксировать в `PROGRESS.md`, `KNOWN_ISSUES.md` и карточках задач.
