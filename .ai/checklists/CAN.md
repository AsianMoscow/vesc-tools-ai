# CAN — чек-лист поиска и проверки CAN

Связанные задачи: `CONN-101`…`CONN-113`. Родитель: `CONN-009`.

Без оборудования выполнять `CONN-101`…`CONN-110`; аппаратные проверки `CONN-111`…`CONN-113` требуют CAN-стенда/второго устройства.

| ID | Проверка | Тип | Статус |
|---|---|---|---|
| CONN-101 | Изучить CAN discovery в upstream | docs/code | todo |
| CONN-102 | Сверить реализацию `can scan` с upstream | docs/code | todo |
| CONN-103 | Проверить кодирование CAN-запроса | test | todo |
| CONN-104 | Проверить декодирование ответа | test | todo |
| CONN-105 | Проверить пустой список устройств | fake-test | todo |
| CONN-106 | Проверить несколько устройств | fake-test | todo |
| CONN-107 | Проверить фильтрацию чужих ответов | fake-test | todo |
| CONN-108 | Проверить таймаут CAN | fake-test | todo |
| CONN-109 | Проверить JSON-контракт `can scan` | schema/docs | todo |
| CONN-110 | Добавить недостающие fake-тесты | test | todo |
| CONN-111 | Найти реальное CAN-устройство | hardware | todo |
| CONN-112 | Проверить `info --can-id` | hardware | todo |
| CONN-113 | Сверить CAN ID и UUID | hardware | todo |

Правила:

- Не выдумывать CAN ID, команды и формат пакетов — только `upstream/vesc_tool` и `docs/PROTOCOL.md`.
- Не изменять `upstream/vesc_tool`; отклонения оформлять патчами в `patches/upstream/`.
- При отсутствии CAN-стенда зафиксировать блокер в `KNOWN_ISSUES.md`, не подменять реальную проверку fake-тестом.
