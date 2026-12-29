# Руководство разработчика

## Структура

```mermaid
flowchart TD
    UI[MainWindow / EntryDialog] --> V[EntryValidator / WeatherEntry]
    UI --> M[WeatherModel: QSqlTableModel]
    M --> DB[(SQLite)]
    UI --> R[DiaryRepository] --> DB
    UI --> F[DiaryIO / ImportWorker]
    F --> J[JSON / XML]
    UI --> A[WeatherClient]
    A --> API[Open-Meteo HTTPS]
    A --> C[JSON cache]
    UI --> U[UdpSync / QUdpSocket]
    UI --> P[ChartWidget / LoadingSpinner]
    UI --> S[QSettings / QTimer]
```

- `src/core` — сущность и бизнес-валидация; диапазоны вынесены в Limits.
- `src/storage` — SQL через параметры, атомарный импорт (transaction/commit/rollback), сериализация и фоновый разбор.
- `src/models` — WeatherModel наследует QSqlTableModel, WeatherFilter наследует QSortFilterProxyModel, делегат рисует температуру. Таблица не хранит данные отдельно.
- `src/api` — асинхронный QNetworkAccessManager, парсер текущей погоды и кэш с отметкой времени. Нет API-ключа. Проверка HTTP-кода, таймаута, JSON и недостающих полей.
- `src/network` — UDP-сокет, JSON-пакеты с типом и ID отправителя. Discovery hello/reply, передача записи без заметки.
- `src/widgets` — форма с QValidator/eventFilter, график и спиннер с QPainter и QPropertyAnimation.
- `src/windows` — окно, действия, темы, QSettings, таймеры, соединения сигналов и слотов.
- `resources` — QSS, SVG-иконки, resources.qrc.
- `tests` — автоматизированные тесты QtTest. `scripts` — сборка и deploy.

## Жизненный цикл
Записи сохраняются сразу после подтверждения формы. База открывается перед моделью; SQL-соединение удаляется после уничтожения модели. Импорт читает файл порциями в QThread (рабочий объект moveToThread, queued connections, прогресс, QMutex), затем валидирует и сохраняет в основном потоке. На уровне модели проверяется содержимое заметки. Прямой вызов paintEvent не используется: обновление через update().

## Форматы
JSON имеет formatVersion:1 и массив entries. XML имеет корень weatherDiary formatVersion="1", дочерние entry и поля. ID — UUID. В XML числа пишутся с достаточной точностью, при загрузке оба формата проверяются общим валидатором. QSaveFile не оставляет частично готовый файл при сбое.

## Тестирование
`ctest --test-dir build --output-on-failure`. Тесты проверяют валидацию, JSON/XML, CRUD, транзакции, повторное открытие SQLite, модель, сортировку, фильтр, парсер HTTP, фоновый импорт, UDP loopback и запуск GUI. Дополнительный реальный HTTP-тест включается переменной DIARY_LIVE_HTTP=1 при доступе к сети. Тесты используют временный каталог, не затрагивают пользовательскую базу.
`-DDIARY_ASAN=ON` включает AddressSanitizer в GCC/Clang. Результаты реальных прогонов в docs/test-results.md.

## Контрольные точки
1.1–1.4 каркас, меню, адаптивность; 2.1–2.3 модель, CRUD, форма; 3.1–3.3 график, анимации, QSS; 4.1–4.3 SQLite, импорт/экспорт, QSettings; 5.1–5.3 фоновый импорт, HTTP/JSON, UDP; 6.1–6.5 проверка, логи, CMake, дистрибутивы и документация. История нового проекта отражает фактическую дату переделки; она не заменяет прошлые этапы семестра.
