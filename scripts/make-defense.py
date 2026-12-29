"""Generate editable defense documents using actual screenshots and test logs."""
from pathlib import Path
import re
from docx import Document
from docx.shared import Cm, Pt
from docx.enum.text import WD_ALIGN_PARAGRAPH
from pptx import Presentation
from pptx.util import Inches, Pt as PP
from pptx.dml.color import RGBColor
from pptx.enum.shapes import MSO_SHAPE
from pptx.enum.text import PP_ALIGN

root=Path(__file__).resolve().parents[1]
docs=root/'docs'
def read(name): return (docs/'evidence'/name).read_text(encoding='utf-8-sig',errors='replace') if (docs/'evidence'/name).exists() else ''
def counts(name):
    m=re.search(r'Totals:\s+(\d+) passed,\s+(\d+) failed,\s+(\d+) skipped',read(name))
    return m.groups() if m else ('?','?','?')
win,linux=counts('windows-qttest.txt'),counts('linux-qttest.txt')
win_live='PASS' in read('windows-live-http.txt') and 'HTTP and cache verified' in read('windows-live-http.txt')
lin_live='PASS' in read('linux-live-http.txt') and 'HTTP and cache verified' in read('linux-live-http.txt')
tests=f"""# Результаты проверок

- Windows: Qt 6.12.1, MinGW/GCC 15.1, CMake Release. CTest 1/1; QtTest {win[0]} passed, {win[1]} failed, {win[2]} skipped (включая init/cleanup).
- Linux: Debian 13, Qt 6.8.2, GCC 14.2, CMake Release. CTest 1/1; QtTest {linux[0]} passed, {linux[1]} failed, {linux[2]} skipped (включая init/cleanup).
- Реальный Open-Meteo HTTP и повторное чтение кэша: Windows {'успешно' if win_live else 'не подтверждено'}, Linux {'успешно' if lin_live else 'не подтверждено'}.
- Тесты: валидация, JSON/XML, SQLite и откат, Model-View, сортировка, фоновой импорт, UDP loopback, добавление/правка/удаление через GUI и запуск/закрытие окна.
- Windows: готовый exe запускался со стандартным системным PATH, без Qt SDK в PATH. Linux: пакет запускается без переменных SDK, в offscreen GUI; попытка X11/Xvfb в этой среде не удалась из-за ограничений дисплея.
- AddressSanitizer: тесты без диагностики ошибок доступа при detect_leaks=0. LeakSanitizer не удалось запустить до конца (ограничение ptrace), поэтому отсутствие утечек полностью не доказано.
- UDP между двумя сокетами на одном компьютере проверен; физическую локальную сеть между двумя устройствами и полностью чистые машины отдельно не проверяли.
- Обновлены устаревшие методы фильтрации Qt 6.12; сборки с -Wall -Wextra -Wpedantic. В raw-логе windeployqt предупреждение об необязательных DX12 компонентах не относится к компиляции.
- Реальные скриншоты интерфейса в screenshots/ (учебные наблюдения обозначены «Демо»).
- Логи прогонов в evidence/; история новой сборки датирована фактическим днём переделки.
"""
(docs/'test-results.md').write_text(tests,encoding='utf-8')

# Word: университетский отчёт по образцу предыдущей ЛР 18.
d=Document()
sec=d.sections[0];sec.page_height=Cm(29.7);sec.page_width=Cm(21);sec.left_margin=Cm(2.5);sec.right_margin=Cm(1.7);sec.top_margin=Cm(2);sec.bottom_margin=Cm(2)
normal=d.styles['Normal'];normal.font.name='Times New Roman';normal.font.size=Pt(12)
normal.paragraph_format.line_spacing=1.1;normal.paragraph_format.space_after=Pt(6)
for n in ('Heading 1','Heading 2','Title'):
 st=d.styles[n];st.font.name='Times New Roman';st.font.size=Pt(15 if n!='Title' else 17);st.font.color.rgb=None
def center(text,bold=False,size=12,before=0,after=5):
 p=d.add_paragraph();p.alignment=WD_ALIGN_PARAGRAPH.CENTER;p.paragraph_format.space_before=Pt(before);p.paragraph_format.space_after=Pt(after)
 r=p.add_run(text);r.bold=bold;r.font.name='Times New Roman';r.font.size=Pt(size);return p
center('МИНИСТЕРСТВО НАУКИ И ВЫСШЕГО ОБРАЗОВАНИЯ',True)
center('РОССИЙСКОЙ ФЕДЕРАЦИИ',True)
center('Федеральное государственное автономное образовательное учреждение высшего образования')
center('«Северо-Кавказский федеральный университет»',True)
center('ОТЧЁТ ПО ЛАБОРАТОРНОЙ РАБОТЕ № 18',True,16,75)
center('Сквозной проект «Погодный дневник»',True,15)
center('Основы кроссплатформенного программирования',False,13)
center('Тема № 21',False,13)
p=d.add_paragraph('Выполнил: Белоусов А.В.\nГруппа ПИЖ-б-о-24-1');p.alignment=WD_ALIGN_PARAGRAPH.RIGHT;p.paragraph_format.space_before=Pt(65)
center('Ставрополь, 2026',False,12,100)
d.add_page_break()
d.add_heading('1. Цель и условие работы',1)
d.add_paragraph('Разработать кроссплатформенное приложение на Qt/C++17 в рамках итоговой лабораторной работы № 18. Тема № 21 «Погодный дневник»: необходимы операции CRUD с записями о погоде, интеграция с погодным API и график динамики температуры.')
d.add_heading('2. Сущности и функции',1)
d.add_paragraph('Основная сущность WeatherEntry описывает наблюдение: уникальный идентификатор UUID, дата, город, температура в °C, влажность, скорость ветра, описание погоды, заметка и источник. Данные хранятся в таблице entries базы SQLite.')
d.add_paragraph('CRUD: создание записи через форму, просмотр в таблице, редактирование формы или заметки, удаление с подтверждением. Поиск, фильтрация и сортировка реализованы моделью-прокси. При сохранении проверяются обязательные поля и диапазоны.')
d.add_heading('3. Архитектура',1)
d.add_paragraph('Разделены модель, интерфейс, хранилище, HTTP-клиент, UDP-сервис и графические виджеты. Qt обеспечивает общий API для двух ОС; CMake собирает необходимые модули.')
d.add_picture(str(docs/'architecture.png'),width=Cm(15.8));center('Рисунок 1 — Архитектура приложения',False,11)
d.add_page_break()
d.add_heading('4. Реализация и запуск на Windows',1)
d.add_paragraph('Главное окно содержит пять пунктов меню, панель инструментов, статус-бар, таблицу и график. Пользователь выбирает город, запрашивает погоду, добавляет запись или заполняет её вручную. История сохраняется после перезапуска.')
d.add_picture(str(docs/'screenshots/windows.png'),width=Cm(16));center('Рисунок 2 — Окно приложения Windows (учебные данные)',False,11)
d.add_paragraph('Проверено: сборка CMake Release, тесты CTest 1/1, CRUD через GUI, запрос Open-Meteo и кэш, запуск WeatherDiary.exe из dist/windows без Qt SDK в PATH. Дистрибутив сформирован windeployqt.')
d.add_heading('5. Собственные компоненты',1)
d.add_paragraph('ChartWidget использует QPainter и события мыши; LoadingSpinner анимирует угол через QPropertyAnimation. NumericFilter пропускает символы числа и служебные клавиши; EntryValidator проверяет бизнес-правила. В QSettings сохраняются тема, размер окна и настройки напоминаний.')
d.add_page_break()
d.add_heading('6. Работа на Linux',1)
d.add_paragraph('На Debian 13 собрана Release-версия Qt 6.8.2. Пакет dist/linux содержит программу, Qt-библиотеки, плагины платформы и SQLite. В этом окружении приложение запускалось с offscreen-платформой Qt; графический интерфейс отрисован на реальном Linux. Запуск на физическом X11-рабочем столе не подтверждён.')
d.add_picture(str(docs/'screenshots/linux.png'),width=Cm(15.8));center('Рисунок 3 — Окно Qt на Linux (offscreen, учебные данные)',False,11)
d.add_paragraph('JSON/XML проверены на сохранение всех полей. Файлы читаются рабочим объектом в QThread, прогресс передаётся сигналом. Пакетное сохранение осуществляется в транзакции SQLite. HTTP-запрос не блокирует интерфейс. UDP проверен локально между двумя сокетами.')
d.add_heading('7. Результаты тестирования',1)
d.add_paragraph(f'Windows: QtTest {win[0]} passed, {win[1]} failed, {win[2]} skipped. Linux: {linux[0]} passed, {linux[1]} failed, {linux[2]} skipped. CTest 1/1 на обеих системах. Отдельные тесты HTTP и кэша: Windows — {"успешно" if win_live else "не подтверждено"}, Linux — {"успешно" if lin_live else "не подтверждено"}. ASan без проверки утечек не выявил ошибок доступа; полный LeakSanitizer ограничен окружением.')
d.add_page_break()
d.add_heading('8. Контрольные точки',1)
for title,desc in [
 ('КТ 1–2','Каркас и адаптивный интерфейс; список WeatherModel; операции CRUD и форма.'),
 ('КТ 3','График температуры QPainter, анимация загрузки и уведомления, светлая и тёмная тема.'),
 ('КТ 4','SQLite, резервное сохранение раз в 60 секунд, JSON/XML и QSettings.'),
 ('КТ 5','QThread, асинхронный HTTP с Open-Meteo, UDP-обмен наблюдениями.'),
 ('КТ 6','Логирование, валидация, CMake, дистрибутивы и документация.')]:
 p=d.add_paragraph();p.add_run(title+': ').bold=True;p.add_run(desc)
d.add_heading('9. Репозиторий и документация',1)
d.add_paragraph('Локальный проект WeatherDiary, версия v1.0. README.md, .gitignore, CHANGELOG.md, docs/user-guide.md, docs/developer-guide.md, docs/checklist.md, docs/test-results.md. Отдельная презентация состоит из шести слайдов.')
d.add_paragraph('Новая версия создана при переделке 29 декабря 2026 г. Ранее выпущенное приложение и его история не изменяются; история нового проекта не имитирует даты семестра. Публичный GitHub-репозиторий: https://github.com/Saymple/weather-diary-qt. Релиз v1.0: https://github.com/Saymple/weather-diary-qt/releases/tag/v1.0.')
d.add_heading('10. Вывод',1)
d.add_paragraph('Реализован погодный дневник с единым интерфейсом, локальным хранением наблюдений, погодным API, графиком и средствами обмена. Проект собирается на Windows и Linux. Для окончательной защиты следует продемонстрировать работу в полноценной графической среде Linux и при возможности проверить UDP между двумя устройствами.')
d.add_heading('Источники',2)
d.add_paragraph('1. СКФУ, ЛР 18: https://el.ncfu.ru/mod/assign/view.php?id=211320\n2. СКФУ, файл «Темы проектов»: https://el.ncfu.ru/mod/resource/view.php?id=209407\n3. Qt 6 Documentation: https://doc.qt.io/qt-6/\n4. Open-Meteo: https://open-meteo.com/')
d.save(str(docs/'ЛР 18 — Погодный дневник.docx'))

# Six slides, flat academic style, editable text and actual evidence.
prs=Presentation();prs.slide_width=Inches(13.333);prs.slide_height=Inches(7.5)
dark=RGBColor(23,57,78);blue=RGBColor(23,97,138);light=RGBColor(241,246,250);muted=RGBColor(82,106,124);white=RGBColor(255,255,255)
def textbox(sl,text,x,y,w,h,size=21,bold=False,color=dark,align=None):
 shape=sl.shapes.add_textbox(Inches(x),Inches(y),Inches(w),Inches(h)); tf=shape.text_frame;tf.word_wrap=True;tf.margin_left=Inches(0);tf.margin_right=Inches(0)
 for i,line in enumerate(text.split('\n')):
  p=tf.paragraphs[0] if i==0 else tf.add_paragraph();p.text=line;p.font.name='Arial';p.font.size=PP(size);p.font.bold=bold;p.font.color.rgb=color
  if align is not None:p.alignment=align
  p.space_after=PP(7)
 return shape
def slide(title=None,sub=None):
 s=prs.slides.add_slide(prs.slide_layouts[6]);s.background.fill.solid();s.background.fill.fore_color.rgb=light
 if title:textbox(s,title,.55,.35,12.2,.7,32,True)
 if sub:textbox(s,sub,.6,1.10,12.05,.48,17,False,muted)
 return s
def picture(s,path,x,y,w,h):
 from PIL import Image
 with Image.open(path) as a: ratio=a.width/a.height
 if w/h>ratio:w=h*ratio
 else:h=w/ratio
 s.shapes.add_picture(str(path),Inches(x),Inches(y),width=Inches(w),height=Inches(h))
def footer(s,n):textbox(s,f'Погодный дневник  /  ЛР 18                                                     {n:02d}',.6,7.02,12,.26,11,False,muted)
s=slide();s.background.fill.fore_color.rgb=dark
textbox(s,'ОСНОВЫ КРОССПЛАТФОРМЕННОГО ПРОГРАММИРОВАНИЯ',.65,.55,12.1,.55,17,True,white)
textbox(s,'Погодный\nдневник',.65,1.75,11.8,2.1,56,True,white)
textbox(s,'Сквозной проект · тема № 21\nQt 6 / C++17 · версия 1.0',.7,4.35,11.7,1.15,25,False,white)
textbox(s,'Белоусов А.В. · ПИЖ-б-о-24-1\nСКФУ, 2026',.7,6.1,11.8,.9,19,False,white)
s=slide('Цель проекта','Вести наблюдения о погоде и анализировать динамику температуры')
textbox(s,'Сущность «Запись»',.65,1.8,5.9,.45,25,True,blue)
textbox(s,'Дата и город\nТемпература, влажность, ветер\nОписание погоды и заметка\nИсточник: вручную, API, кэш или демо',.65,2.45,5.9,3.8,23)
textbox(s,'Какие действия выполняются',6.9,1.8,5.8,.6,25,True,blue)
textbox(s,'Добавление, просмотр, изменение, удаление\nПоиск, фильтрация и сортировка\nПолучение погоды и график\nИмпорт, экспорт и резервирование',6.9,2.45,5.8,4,22)
footer(s,2)
s=slide('Главное окно и CRUD','Таблица наблюдений, поиск, график и текущая погода')
picture(s,docs/'screenshots/windows.png',.65,1.62,9.25,5.15)
textbox(s,'Windows',10.05,1.75,2.75,.65,23,True,blue)
textbox(s,'QMainWindow\nQTableView\nQSqlTableModel\nQPainter\n\nУчебные значения помечены «Демо».',10.05,2.5,2.7,4.3,18)
footer(s,3)
s=slide('Архитектура','Интерфейс и хранение данных отделены от сетевых сервисов')
picture(s,docs/'architecture.png',.65,1.65,12.1,5.15);footer(s,4)
s=slide('Кроссплатформенная версия','Один исходный код, два дистрибутива')
picture(s,docs/'screenshots/linux.png',.65,1.65,8.0,5.08)
textbox(s,'Linux',8.9,1.85,3.9,.5,25,True,blue)
textbox(s,'Qt 6.8.2, Debian 13\nGUI отрисован в offscreen\n\nCMake + Qt-библиотеки\nSQLite plugin\n\nWindows: Qt 6.12.1, windeployqt',8.9,2.6,3.85,4.15,20)
footer(s,5)
s=slide('Проверка и демонстрация','Функции проверены автоматизированными тестами и запуском пакетов')
textbox(s,'Проверки',.65,1.85,5.6,.5,26,True,blue)
textbox(s,'CTest: 1/1 на Windows и Linux\nCRUD и валидация\nJSON/XML и SQLite\nHTTP + кэш, UDP loopback\nФоновый импорт и интерфейс',.65,2.45,5.9,3.8,22)
textbox(s,'Что показать на защите',6.8,1.85,5.9,.5,26,True,blue)
textbox(s,'Запустить приложение\nДобавить наблюдение из API\nИзменить, фильтровать и сохранить\nЭкспортировать JSON/XML\nПоказать docs и dist',6.8,2.45,5.8,3.7,22)
textbox(s,'Ограничения: физический LAN и полноценный графический сеанс Linux отдельно не проверены.',.65,6.4,12.0,.38,15,False,muted)
footer(s,6)
prs.save(str(docs/'Презентация.pptx'))
print('Created report and 6-slide presentation')
