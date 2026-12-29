# Инициализирует новую локальную историю текущей переделки по модулям.
# Не переписывает и не публикует старый репозиторий. Даты — реальные.
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
if(Test-Path (Join-Path $root '.git')){throw 'Репозиторий уже существует'}
& git -C $root init -b main
if($LASTEXITCODE -ne 0){throw 'git init failed'}
& git -C $root config user.name 'Dot'
& git -C $root config user.email 'dot@users.noreply.github.com'
& git -C $root config core.autocrlf false
function Commit-Module([string]$message,[string[]]$paths){
  & git -C $root add -- @paths
  if($LASTEXITCODE -ne 0){throw "git add: $message"}
  & git -C $root commit -m $message
  if($LASTEXITCODE -ne 0){throw "git commit: $message"}
}
Commit-Module 'Настроить исключения Git и описать назначение проекта' @('.gitignore','README.md','Как открыть.txt')
Commit-Module 'Добавить конфигурацию сборки CMake и C++17' @('CMakeLists.txt')
Commit-Module 'Описать запись погоды и правила валидации' @('src/core')
Commit-Module 'Реализовать хранилище SQLite и транзакции' @('src/storage/repository.h','src/storage/repository.cpp')
Commit-Module 'Добавить сериализацию JSON/XML и рабочий объект импорта' @('src/storage/diaryio.h','src/storage/diaryio.cpp')
Commit-Module 'Подключить табличную модель, фильтр и делегат' @('src/models')
Commit-Module 'Реализовать HTTP-клиент Open-Meteo и проверку кэша' @('src/api')
Commit-Module 'Добавить обнаружение и обмен наблюдениями по UDP' @('src/network')
Commit-Module 'Нарисовать интерактивный температурный график и спиннер' @('src/widgets/chartwidget.h','src/widgets/chartwidget.cpp')
Commit-Module 'Создать форму наблюдения и фильтр числового ввода' @('src/widgets/entrydialog.h','src/widgets/entrydialog.cpp')
Commit-Module 'Связать модули в едином окне, добавить действия и настройки' @('src/windows')
Commit-Module 'Добавить запуск, изолированный профиль и файловый журнал' @('src/main.cpp')
Commit-Module 'Создать SVG-иконки действий' @('resources/icons')
Commit-Module 'Подготовить светлую и тёмную темы' @('resources/styles')
Commit-Module 'Зарегистрировать ресурсы приложения' @('resources/resources.qrc','resources/images','resources/translations')
Commit-Module 'Добавить набор QtTest для данных и GUI' @('tests')
Commit-Module 'Подготовить deploy для Linux' @('scripts/deploy-linux.sh','scripts/README-linux.txt')
Commit-Module 'Подготовить сборку и deploy для Windows' @('scripts/build-windows.ps1','scripts/deploy-windows.ps1')
Commit-Module 'Описать использование и архитектуру приложения' @('docs/user-guide.md','docs/developer-guide.md','docs/git-release.md','docs/architecture.svg','docs/architecture.png')
Commit-Module 'Зафиксировать результаты проверки и скриншоты двух ОС' @('docs/checklist.md','docs/test-results.md','docs/screenshots')
Commit-Module 'Добавить отчёт и презентацию для защиты' @('docs/ЛР 18 — Погодный дневник.docx','docs/Презентация.pptx','scripts/make-defense.py')
Commit-Module 'Описать выпуск версии 1.0' @('CHANGELOG.md','scripts/init-git.ps1')
& git -C $root tag -a v1.0 -m 'Погодный дневник: проверенная версия 1.0'
if($LASTEXITCODE -ne 0){throw 'tag failed'}
& git -C $root log -1 --oneline
& git -C $root rev-list --count HEAD
& git -C $root tag
& git -C $root status --short
