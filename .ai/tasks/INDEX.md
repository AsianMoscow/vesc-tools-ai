# INDEX — атомарные задачи для передачи другого ИИ

> Обновлено: 2026-12-22. Всего атомарных задач: **108**. Статусы: **done — 24**, **todo — 84**.

Карточки в YAML: `.ai/tasks/<ID>.yaml`. Каждая задача самодостаточна: цель, зависимости, требования, шаги, критерии приёмки и запреты. Перед выполнением использовать `.ai/prompts/START.md` и `.ai/prompts/EXECUTE_TASK.md`.

Обозначения требований: `hardware` — нужен реальный контроллер/CAN-стенд; `windows` — нужен Windows-хост; `owner_permission` — требуется явное разрешение владельца перед записью.

## Сводка

| Группа | Задач | done | todo |
|---|---:|---:|---:|
| AI (актуализация и публикация) | 22 | 22 | 0 |
| CONF (Custom Configuration) | 12 | 0 | 12 |
| CONN (CAN) | 13 | 0 | 13 |
| DIAG (температура) | 10 | 0 | 10 |
| TEST (история) | 15 | 2 | 13 |
| TEST (контроллер) | 20 | 0 | 20 |
| TEST (сверка VESC Tool) | 16 | 0 | 16 |
| **Итого** | **108** | **24** | **84** |

## AI (актуализация и публикация)

| ID | P | Статус | Требования | Заголовок |
|---|---|---|---|---|
| [AI-101](AI-101.yaml) | P0 | done | — | Пересчитать статусы задач |
| [AI-102](AI-102.yaml) | P0 | done | — | Актуализировать CONTEXT |
| [AI-103](AI-103.yaml) | P0 | done | — | Переписать HANDOFF |
| [AI-104](AI-104.yaml) | P0 | done | — | Актуализировать KI-006 |
| [AI-105](AI-105.yaml) | P0 | done | — | Актуализировать KI-012 |
| [AI-106](AI-106.yaml) | P0 | done | — | Актуализировать KI-017 |
| [AI-107](AI-107.yaml) | P0 | done | — | Сверить CLI с реализацией |
| [AI-108](AI-108.yaml) | P0 | done | — | Сверить JSON-схемы с CLI |
| [AI-109](AI-109.yaml) | P0 | done | — | Составить матрицу аппаратных проверок |
| [AI-110](AI-110.yaml) | P0 | done | — | Зафиксировать базовый результат автотестов |
| [AI-111](AI-111.yaml) | P1 | done | — | Создать англоязычный README.md |
| [AI-112](AI-112.yaml) | P1 | done | — | Перенести русскоязычную версию в README.ru.md |
| [AI-113](AI-113.yaml) | P1 | done | — | Добавить взаимные ссылки переключения языков |
| [AI-114](AI-114.yaml) | P1 | done | — | Актуализировать обе версии согласно текущему состоянию проекта |
| [AI-115](AI-115.yaml) | P1 | done | — | Проверить ссылки, команды и примеры использования |
| [AI-116](AI-116.yaml) | P1 | done | — | Проверить актуальность документации и README |
| [AI-117](AI-117.yaml) | P1 | done | — | Проверить сборку и автоматические тесты |
| [AI-118](AI-118.yaml) | P1 | done | — | Проверить отсутствие секретов и артефактов |
| [AI-119](AI-119.yaml) | P1 | done | — | Закоммитить изменения и отправить в dev |
| [AI-120](AI-120.yaml) | P1 | done | Owner | Выполнить merge dev -> main |
| [AI-121](AI-121.yaml) | P1 | done | Owner | Отправить изменения в origin/main |
| [AI-122](AI-122.yaml) | P1 | done | — | Проверить синхронизацию веток на GitHub |

## CONF (Custom Configuration)

| ID | P | Статус | Требования | Заголовок |
|---|---|---|---|---|
| [CONF-101](CONF-101.yaml) | P1 | todo | — | Изучить механизм Custom Configuration в upstream |
| [CONF-102](CONF-102.yaml) | P1 | todo | — | Проверить определение количества custom-конфигураций |
| [CONF-103](CONF-103.yaml) | P1 | todo | — | Проверить загрузку XML-метаданных |
| [CONF-104](CONF-104.yaml) | P1 | todo | — | Проверить разбор XML |
| [CONF-105](CONF-105.yaml) | P1 | todo | — | Проверить десериализацию значений |
| [CONF-106](CONF-106.yaml) | P1 | todo | — | Проверить отсутствие custom-конфигураций |
| [CONF-107](CONF-107.yaml) | P1 | todo | — | Добавить fake-устройство с custom-конфигурацией |
| [CONF-108](CONF-108.yaml) | P1 | todo | — | Добавить тест повреждённых метаданных |
| [CONF-109](CONF-109.yaml) | P1 | todo | — | Добавить тест неподдерживаемой конфигурации |
| [CONF-110](CONF-110.yaml) | P1 | todo | HW, Win | Проверить чтение на совместимом контроллере |
| [CONF-111](CONF-111.yaml) | P1 | todo | HW, Win | Сверить значения с VESC Tool |
| [CONF-112](CONF-112.yaml) | P1 | todo | — | Актуализировать документацию и ограничения |

## CONN (CAN)

| ID | P | Статус | Требования | Заголовок |
|---|---|---|---|---|
| [CONN-101](CONN-101.yaml) | P0 | todo | — | Изучить CAN discovery в upstream |
| [CONN-102](CONN-102.yaml) | P0 | todo | — | Проверить существующую реализацию can scan |
| [CONN-103](CONN-103.yaml) | P0 | todo | — | Проверить кодирование CAN-запроса |
| [CONN-104](CONN-104.yaml) | P0 | todo | — | Проверить декодирование ответа |
| [CONN-105](CONN-105.yaml) | P0 | todo | — | Проверить обработку пустого списка устройств |
| [CONN-106](CONN-106.yaml) | P0 | todo | — | Проверить обработку нескольких устройств |
| [CONN-107](CONN-107.yaml) | P0 | todo | — | Проверить фильтрацию чужих ответов |
| [CONN-108](CONN-108.yaml) | P0 | todo | — | Проверить таймаут CAN |
| [CONN-109](CONN-109.yaml) | P0 | todo | — | Проверить контракт JSON для CAN |
| [CONN-110](CONN-110.yaml) | P0 | todo | — | Добавить недостающие fake-тесты |
| [CONN-111](CONN-111.yaml) | P0 | todo | HW, Win | Проверить обнаружение реального CAN-устройства |
| [CONN-112](CONN-112.yaml) | P0 | todo | HW, Win | Проверить info --can-id |
| [CONN-113](CONN-113.yaml) | P0 | todo | HW, Win | Проверить соответствие CAN ID и UUID |

## DIAG (температура)

| ID | P | Статус | Требования | Заголовок |
|---|---|---|---|---|
| [DIAG-101](DIAG-101.yaml) | P0 | todo | — | Найти источник температуры в upstream |
| [DIAG-102](DIAG-102.yaml) | P0 | todo | — | Проверить декодирование температуры |
| [DIAG-103](DIAG-103.yaml) | P0 | todo | — | Проверить формирование JSON температуры |
| [DIAG-104](DIAG-104.yaml) | P0 | todo | — | Изучить обработку отсутствующего датчика |
| [DIAG-105](DIAG-105.yaml) | P0 | todo | HW, Win | Повторно считать температуру |
| [DIAG-106](DIAG-106.yaml) | P0 | todo | HW, Win | Прочитать настройки температурного датчика |
| [DIAG-107](DIAG-107.yaml) | P0 | todo | HW, Win | Сверить температуру с VESC Tool |
| [DIAG-108](DIAG-108.yaml) | P0 | todo | HW, Win | Уточнить физическое наличие датчика |
| [DIAG-109](DIAG-109.yaml) | P0 | todo | — | Определить причину показания температуры |
| [DIAG-110](DIAG-110.yaml) | P0 | todo | — | Добавить регрессионный тест температуры |

## TEST (история)

| ID | P | Статус | Требования | Заголовок |
|---|---|---|---|---|
| [TEST-201](TEST-201.yaml) | P1 | todo | — | Проверить структуру локального репозитория истории |
| [TEST-202](TEST-202.yaml) | P1 | todo | HW, Win | Проверить создание history snapshot |
| [TEST-203](TEST-203.yaml) | P1 | todo | — | Проверить ветку motor по существующей истории |
| [TEST-204](TEST-204.yaml) | P1 | todo | — | Проверить ветку app по существующей истории |
| [TEST-205](TEST-205.yaml) | P1 | done | Owner | Проверить содержимое history log |
| [TEST-206](TEST-206.yaml) | P1 | todo | — | Проверить history show |
| [TEST-207](TEST-207.yaml) | P1 | todo | — | Проверить history diff |
| [TEST-208](TEST-208.yaml) | P1 | done | Owner | Проверить history verify |
| [TEST-209](TEST-209.yaml) | P1 | todo | — | Проверить history export |
| [TEST-210](TEST-210.yaml) | P1 | todo | HW, Win | Проверить history restore --dry-run |
| [TEST-211](TEST-211.yaml) | P1 | todo | — | Проверить группировку по request-id |
| [TEST-212](TEST-212.yaml) | P1 | todo | — | Проверить полноту сообщений BEFORE |
| [TEST-213](TEST-213.yaml) | P1 | todo | — | Проверить полноту сообщений AFTER |
| [TEST-214](TEST-214.yaml) | P1 | todo | — | Проверить соответствие истории формату COMMIT_FORMAT |
| [TEST-215](TEST-215.yaml) | P1 | todo | HW, Win, Owner | Проверить восстановление из истории с записью |

## TEST (контроллер)

| ID | P | Статус | Требования | Заголовок |
|---|---|---|---|---|
| [TEST-101](TEST-101.yaml) | P1 | todo | Win | Проверить ports |
| [TEST-102](TEST-102.yaml) | P1 | todo | HW, Win | Проверить scan |
| [TEST-103](TEST-103.yaml) | P1 | todo | HW, Win | Проверить info |
| [TEST-104](TEST-104.yaml) | P1 | todo | HW, Win | Проверить полный ответ status |
| [TEST-105](TEST-105.yaml) | P1 | todo | HW, Win | Проверить faults |
| [TEST-106](TEST-106.yaml) | P1 | todo | HW, Win | Проверить полноту diagnostics |
| [TEST-107](TEST-107.yaml) | P1 | todo | HW, Win | Проверить поток JSONL monitor |
| [TEST-108](TEST-108.yaml) | P1 | todo | HW, Win | Проверить штатное завершение monitor |
| [TEST-109](TEST-109.yaml) | P1 | todo | HW, Win | Проверить config list для motor |
| [TEST-110](TEST-110.yaml) | P1 | todo | HW, Win | Проверить config list для app |
| [TEST-111](TEST-111.yaml) | P1 | todo | HW, Win | Проверить config describe для motor |
| [TEST-112](TEST-112.yaml) | P1 | todo | HW, Win | Проверить config describe для app |
| [TEST-113](TEST-113.yaml) | P1 | todo | HW, Win | Проверить полный backup |
| [TEST-114](TEST-114.yaml) | P1 | todo | HW, Win | Проверить пустой diff неизменённого backup |
| [TEST-115](TEST-115.yaml) | P1 | todo | HW, Win | Проверить config restore --dry-run |
| [TEST-116](TEST-116.yaml) | P1 | todo | HW, Win | Проверить отклонение недопустимого параметра без записи |
| [TEST-117](TEST-117.yaml) | P1 | todo | HW, Win | Проверить обрыв USB во время чтения |
| [TEST-118](TEST-118.yaml) | P1 | todo | HW, Win | Проверить несовпадение UUID |
| [TEST-119](TEST-119.yaml) | P1 | todo | HW, Win | Проверить несовместимую прошивку |
| [TEST-120](TEST-120.yaml) | P1 | todo | HW, Win, Owner | Проверить полный цикл обратимого изменения и восстановления |

## TEST (сверка VESC Tool)

| ID | P | Статус | Требования | Заголовок |
|---|---|---|---|---|
| [TEST-301](TEST-301.yaml) | P1 | todo | — | Подготовить таблицу сравнения показателей |
| [TEST-302](TEST-302.yaml) | P1 | todo | HW, Win | Сверить идентификацию устройства |
| [TEST-303](TEST-303.yaml) | P1 | todo | HW, Win | Сверить версию прошивки |
| [TEST-304](TEST-304.yaml) | P1 | todo | HW, Win | Сверить напряжение батареи |
| [TEST-305](TEST-305.yaml) | P1 | todo | HW, Win | Сверить входной ток |
| [TEST-306](TEST-306.yaml) | P1 | todo | HW, Win | Сверить моторный ток |
| [TEST-307](TEST-307.yaml) | P1 | todo | HW, Win | Сверить ERPM |
| [TEST-308](TEST-308.yaml) | P1 | todo | HW, Win | Сверить температуру контроллера |
| [TEST-309](TEST-309.yaml) | P1 | todo | HW, Win | Сверить температуру мотора с VESC Tool |
| [TEST-310](TEST-310.yaml) | P1 | todo | HW, Win | Сверить ADC1 |
| [TEST-311](TEST-311.yaml) | P1 | todo | HW, Win | Сверить ADC2 |
| [TEST-312](TEST-312.yaml) | P1 | todo | HW, Win | Сверить коды ошибок |
| [TEST-313](TEST-313.yaml) | P1 | todo | HW, Win | Сверить конфигурацию motor |
| [TEST-314](TEST-314.yaml) | P1 | todo | HW, Win | Сверить конфигурацию app |
| [TEST-315](TEST-315.yaml) | P1 | todo | HW, Win | Сверить backup с XML VESC Tool |
| [TEST-316](TEST-316.yaml) | P1 | todo | — | Подготовить итоговый протокол расхождений |

## Правила передачи

- Брать одну задачу, переводить карточку в `in_progress`, выполнять только её объём.
- Сначала P0, затем P1; учитывать `depends_on` и доступность оборудования.
- Результаты проверок фиксировать в `.ai/PROGRESS.md` и профильном чек-листе (`.ai/checklists/`).
- Родительские задачи `.ai/TASKS.md` (`TEST-005`, `TEST-010`, `TEST-016`, `CONN-009`, `CONF-003`) закрывать после выполнения всех входящих атомов.
- `--apply`, `config restore --apply`, `history restore --apply` — только с явного разрешения владельца в текущей задаче.
