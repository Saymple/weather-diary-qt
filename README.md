# Погодный дневник • WeatherDiary v1.0

Кроссплатформенное приложение Qt 6/C++17 для хранения личных наблюдений за погодой. Тема №21 из перечня сквозных проектов (ЛР 18). Главная сущность — запись: дата, город, температура, влажность, скорость ветра, описание, заметка и источник.

## Возможности
- Добавить, изменить или удалить наблюдение; поиск, фильтр и сортировка.
- Получить текущую погоду Open-Meteo, сохранить наблюдение, открыть кэш без интернета.
- Интерактивный график температуры и статистика по отфильтрованным записям.
- SQLite, автоматическая запись изменений, JSON-резервирование раз в 60 секунд.
- Импорт и экспорт JSON/XML, фоновый разбор файла, архивы.
- Обмен наблюдениями UDP, светлая/тёмная тема, настройки, напоминания, журнал действий.

## Запуск
- Windows: `dist/windows/WeatherDiary.exe` (после создания пакета).
- Linux x86_64: `cd dist/linux && ./run.sh`.
- Qt Creator: открыть корневой **CMakeLists.txt**, выбрать Qt 6 MinGW 64-bit (Windows) или Desktop Qt 6 (Linux), Configure Project, Ctrl+R.
- Чистый профиль с учебными данными: `WeatherDiary --data-dir ./demo --demo`. В программе также можно выбрать Правка → Добавить демонстрационные данные. Учебные значения помечены «Демо».

## Сборка
Нужны CMake ≥ 3.21, C++17, Qt 6 (Core, Gui, Widgets, Sql, Network, Test и QSQLITE).
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```
В Windows можно выполнить `scripts/build-windows.ps1` в PowerShell, указав путь к своему Qt и инструментам. Скрипт выполняет сборку, тесты, windeployqt. В Linux:
```bash
./scripts/deploy-linux.sh build/WeatherDiary dist/linux
```
Qt распространяется динамически вместе с платформенными плагинами, SQLite-драйвером и лицензиями. Системные библиотеки Linux (glibc, X11, XCB, OpenSSL, SQLite, OpenGL, шрифты) должны быть установлены в ОС. Для Windows используется windeployqt; проверка запуска на ПК без Qt требует отдельного чистого ПК/виртуальной машины.

## Данные
По умолчанию каталог QStandardPaths::AppDataLocation; путь можно открыть через «Вид → Открыть папку данных». Файлы: diary.sqlite, settings.ini, log.txt, cache/, archives/autosave.json. Для отдельных профилей используйте `--data-dir`. Сетевые запросы выполняются по кнопке. UDP включается вручную, заметки не передаются. Данные API: [Open-Meteo](https://open-meteo.com/).

## Репозиторий и релиз

https://github.com/Saymple/weather-diary-qt

[Релиз v1.0](https://github.com/Saymple/weather-diary-qt/releases/tag/v1.0) — архивы Windows и Linux.

## Документация
- [Руководство пользователя](docs/user-guide.md)
- [Руководство разработчика](docs/developer-guide.md)
- [История версий](CHANGELOG.md)
- [Проверка по чек-листу](docs/checklist.md)
- [Презентация](docs/Презентация.pptx) 
