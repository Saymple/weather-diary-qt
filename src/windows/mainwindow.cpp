#include "mainwindow.h"
#include "widgets/entrydialog.h"
#include "storage/diaryio.h"
#include <QtWidgets>
#include <QDesktopServices>
#include <QFileSystemModel>
#include <QFileInfo>
#include <QDir>
#include <QUrl>
#include <QDateTime>
#include <QSqlError>
#include <algorithm>
#include <numeric>

namespace {
constexpr int INITIAL_WIDTH=1180;
constexpr int INITIAL_HEIGHT=820;
constexpr int MIN_WIDTH=820;
constexpr int MIN_HEIGHT=600;
constexpr int MIN_REMINDERS=1;
constexpr int MAX_REMINDERS=1440;
constexpr int MILLIS_PER_MINUTE=60000;
constexpr int TOAST_PAUSE=1700;
}
MainWindow::MainWindow(QString dataDir,QWidget *parent)
  :QMainWindow(parent),m_dataDir(std::move(dataDir)),
    m_repository(std::make_unique<DiaryRepository>(QDir(m_dataDir).filePath("diary.sqlite"))),
    m_settings(QDir(m_dataDir).filePath("settings.ini"),QSettings::IniFormat) {
    setWindowTitle("Погодный дневник");
    setWindowIcon(QIcon(":/icons/weather.svg"));
    resize(INITIAL_WIDTH,INITIAL_HEIGHT);setMinimumSize(MIN_WIDTH,MIN_HEIGHT);
    QString err;
    if(!m_repository->open(err)) {error(err);return;}
    m_model=new WeatherModel(m_repository->database(),this);
    if(m_model->lastError().isValid()) {error(m_model->lastError().text());return;}
    m_filter=new WeatherFilter(this);m_filter->setSourceModel(m_model);
    m_weather=new WeatherClient(QDir(m_dataDir).filePath("cache"),this);
    m_udp=new UdpSync(this);
    buildUi();setupActions();
    connect(m_model,&WeatherModel::diaryChanged,this,[this]{qInfo("Note updated");updateSummary();});
    connect(m_model,&WeatherModel::validationError,this,&MainWindow::error);
    connect(m_weather,&WeatherClient::busyChanged,this,[this](bool busy) {
        m_getWeather->setEnabled(!busy);m_city->setEnabled(!busy);m_spinner->setBusy(busy);
        if(busy){m_details->setText("Запрашиваем погоду…");m_addWeather->setEnabled(false);}
    });
    connect(m_weather,&WeatherClient::weatherReady,this,[this](const WeatherEntry &e,const QString &detail){
        m_onlineEntry=e;
        m_current->setText(QString("%1 °C  •  %2  |  %3%  |  %4 км/ч").arg(e.temperature,0,'f',1)
                .arg(e.condition).arg(e.humidity).arg(e.wind,0,'f',1));
        m_details->setText(e.city+" — "+detail);m_addWeather->setEnabled(true);qInfo("Weather received");
    });
    connect(m_weather,&WeatherClient::errorOccurred,this,[this](const QString &err){m_details->setText(err);qWarning().noquote()<<err;});
    connect(m_udp,&UdpSync::message,this,[this](const QString &s){statusBar()->showMessage(s,Limits::NOTIFY_MS);});
    connect(m_udp,&UdpSync::peerDiscovered,this,[this](const QString &s){inform("UDP: обнаружен "+s);});
    connect(m_udp,&UdpSync::entryReceived,this,[this](const WeatherEntry &e,const QString &address){
        if(QMessageBox::question(this,"Получено наблюдение",QString("От %1: %2, %3 °C. Добавить в дневник?")
               .arg(address,e.city).arg(e.temperature))==QMessageBox::Yes) {
            auto entry=e;entry.source="UDP";saveEntry(entry);
        }
    });
    // Записи сразу сохраняются в SQLite. Раз в минуту создаём страховочную копию.
    m_autosave.setInterval(Limits::AUTOSAVE_MS);
    connect(&m_autosave,&QTimer::timeout,this,[this]{backupNow();});
    m_autosave.start();
    connect(&m_reminder,&QTimer::timeout,this,&MainWindow::reminder);
#ifdef Q_OS_WIN
    if(QSystemTrayIcon::isSystemTrayAvailable()) {
        m_tray=new QSystemTrayIcon(windowIcon(),this);m_tray->setToolTip(windowTitle());m_tray->show();
        connect(m_tray,&QSystemTrayIcon::activated,this,[this](QSystemTrayIcon::ActivationReason reason){
            if(reason==QSystemTrayIcon::Trigger){showNormal();raise();activateWindow();}
        });
    }
#endif
    const int minutes=qBound(MIN_REMINDERS,m_settings.value("reminderMinutes",60).toInt(),MAX_REMINDERS);
    if(m_settings.value("reminder",false).toBool())m_reminder.start(minutes*MILLIS_PER_MINUTE);
    applyTheme(m_settings.value("dark",false).toBool());
    restoreGeometry(m_settings.value("geometry").toByteArray());
    m_ready=true;refresh();qInfo("WeatherDiary opened");
}
MainWindow::~MainWindow() {
    if(m_importThread) {m_importThread->quit();m_importThread->wait();}
    if(m_udp)m_udp->stop();
    if(m_table)m_table->setModel(nullptr);
    delete m_filter;m_filter=nullptr;
    delete m_model;m_model=nullptr;
    qInfo("WeatherDiary closed");
}
void MainWindow::buildUi() {
    auto root=new QWidget(this);setCentralWidget(root);
    auto outer=new QVBoxLayout(root);outer->setContentsMargins(14,10,14,8);outer->setSpacing(7);
    auto top=new QHBoxLayout;
    auto title=new QLabel("Погодный дневник",root);title->setObjectName("pageTitle");top->addWidget(title);
    top->addStretch();
    auto badge=new QLabel("ЛИЧНЫЕ НАБЛЮДЕНИЯ  •  v1.0",root);badge->setObjectName("muted");top->addWidget(badge);
    outer->addLayout(top);
    auto weather=new QGroupBox("Текущая погода",root);auto wl=new QVBoxLayout(weather);
    auto row=new QHBoxLayout;m_city=new QComboBox(weather);m_city->setEditable(true);
    m_city->addItems({"Ставрополь","Москва","Санкт-Петербург"});
    m_city->setCurrentText(m_settings.value("city","Ставрополь").toString());m_city->setMinimumWidth(210);
    m_getWeather=new QPushButton("Обновить погоду",weather);m_getWeather->setObjectName("primary");
    auto cache=new QPushButton("Из кэша",weather);
    m_spinner=new LoadingSpinner(weather);
    m_addWeather=new QPushButton("В дневник",weather);m_addWeather->setEnabled(false);
    row->addWidget(m_city,1);row->addWidget(m_getWeather);row->addWidget(cache);row->addWidget(m_spinner);row->addWidget(m_addWeather);wl->addLayout(row);
    m_current=new QLabel("Получите погоду выбранного города",weather);m_current->setObjectName("weatherValue");wl->addWidget(m_current);
    m_details=new QLabel("Open-Meteo • погодные данные загружаются по запросу",weather);m_details->setWordWrap(true);m_details->setObjectName("muted");wl->addWidget(m_details);
    outer->addWidget(weather);
    connect(m_getWeather,&QPushButton::clicked,this,[this]{m_weather->fetch(m_city->currentText());});
    connect(cache,&QPushButton::clicked,this,[this]{m_weather->loadCache(m_city->currentText());});
    connect(m_addWeather,&QPushButton::clicked,this,[this]{
        if(m_onlineEntry.id.isEmpty())return;
        auto e=m_onlineEntry;e.id.clear();EntryDialog dialog(e,this);
        if(dialog.exec()==QDialog::Accepted)saveEntry(dialog.entry());
    });
    auto filters=new QHBoxLayout;
    m_search=new QLineEdit(root);m_search->setObjectName("search");m_search->setPlaceholderText("Поиск по городу, дате или заметке…");m_search->setClearButtonEnabled(true);
    m_condition=new QComboBox(root);m_condition->addItem("Вся погода","");for(const auto &c:conditions())m_condition->addItem(c,c);
    auto add=new QPushButton("+ Новая запись",root);add->setObjectName("primary");
    auto edit=new QPushButton("Изменить",root);auto remove=new QPushButton("Удалить",root);
    filters->addWidget(m_search,1);filters->addWidget(m_condition);filters->addWidget(add);filters->addWidget(edit);filters->addWidget(remove);outer->addLayout(filters);
    connect(add,&QPushButton::clicked,this,&MainWindow::addEntry);connect(edit,&QPushButton::clicked,this,&MainWindow::editEntry);
    connect(remove,&QPushButton::clicked,this,&MainWindow::deleteEntry);
    connect(m_search,&QLineEdit::textChanged,this,[this](const QString &s){m_filter->setSearch(s);updateSummary();});
    connect(m_condition,&QComboBox::currentIndexChanged,this,[this]{m_filter->setCondition(m_condition->currentData().toString());updateSummary();});
    auto split=new QSplitter(Qt::Vertical,root);
    m_table=new QTableView(split);m_table->setObjectName("diaryTable");m_table->setModel(m_filter);m_table->hideColumn(WeatherModel::Id);
    m_table->setMinimumHeight(140);m_table->setAlternatingRowColors(true);m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);m_table->setSortingEnabled(true);
    m_table->sortByColumn(WeatherModel::Date,Qt::DescendingOrder);m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(WeatherModel::Note,QHeaderView::Stretch);
    m_table->setColumnWidth(WeatherModel::Date,102);m_table->setColumnWidth(WeatherModel::City,112);
    m_table->setColumnWidth(WeatherModel::Temperature,110);m_table->setColumnWidth(WeatherModel::Humidity,105);
    m_table->setColumnWidth(WeatherModel::Wind,100);m_table->setColumnWidth(WeatherModel::Condition,150);m_table->setColumnWidth(WeatherModel::Source,110);
    m_table->setItemDelegate(new WeatherDelegate(m_table));
    connect(m_table,&QTableView::doubleClicked,this,[this](const QModelIndex &i){if(i.column()!=WeatherModel::Note)editEntry();});
    auto graph=new QGroupBox("Динамика температуры • последние 60 наблюдений",split);
    auto gl=new QVBoxLayout(graph);m_stats=new QLabel(graph);m_stats->setObjectName("weatherValue");gl->addWidget(m_stats);
    m_chart=new ChartWidget(graph);m_chart->setMinimumHeight(140);gl->addWidget(m_chart,1);
    split->setChildrenCollapsible(false);split->addWidget(m_table);split->addWidget(graph);split->setStretchFactor(0,3);split->setStretchFactor(1,2);split->setSizes({190,210});
    outer->addWidget(split,1);
    m_progress=new QProgressBar(root);m_progress->setRange(0,100);m_progress->hide();outer->addWidget(m_progress);
    m_toast=new QLabel(statusBar());m_toast->setObjectName("toast");m_toast->hide();statusBar()->addPermanentWidget(m_toast);
    statusBar()->showMessage("Данные сохраняются автоматически");
}
void MainWindow::setupActions() {
    const auto create=[this](QMenu *menu,const QString &title,const QKeySequence &shortcut,auto fn) {
        QAction *a=menu->addAction(title);if(!shortcut.isEmpty())a->setShortcut(shortcut);
        connect(a,&QAction::triggered,this,fn);qInfo().noquote()<<"Action created:"<<title;return a;
    };
    auto file=menuBar()->addMenu("Файл");auto edit=menuBar()->addMenu("Правка");auto view=menuBar()->addMenu("Вид");
    auto network=menuBar()->addMenu("Сеть");auto help=menuBar()->addMenu("Справка");
    auto add=create(file,"Новая запись",QKeySequence::New,&MainWindow::addEntry);
    auto save=create(file,"Сохранить резервную копию",QKeySequence::Save,[this]{backupNow();});
    create(file,"Импорт JSON/XML",QKeySequence::Open,&MainWindow::importFile);
    create(file,"Экспорт JSON",{},[this]{exportFile(false);});create(file,"Экспорт XML",{},[this]{exportFile(true);});
    create(file,"Папка архивов",{},&MainWindow::showArchives);
    create(file,"Выход",QKeySequence::Quit,&QWidget::close);
    auto change=create(edit,"Изменить запись",{},&MainWindow::editEntry);
    auto remove=create(edit,"Удалить запись",QKeySequence("Ctrl+D"),&MainWindow::deleteEntry);
    auto search=create(edit,"Поиск",QKeySequence::Find,[this]{m_search->setFocus();m_search->selectAll();});
    create(edit,"Добавить демонстрационные данные",{},[this]{
        if(QMessageBox::question(this,"Демо","Добавить 7 явно обозначенных учебных наблюдений?")==QMessageBox::Yes)initializeDemo();
    });
    create(view,"Настройки",{},&MainWindow::showSettings);
    auto dark=create(view,"Тёмная тема",{},[this]{applyTheme(!m_settings.value("dark",false).toBool());});Q_UNUSED(dark)
    create(view,"Открыть папку данных",{},[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(m_dataDir));});
    create(network,"UDP-обмен наблюдениями",{},&MainWindow::showLan);
    create(network,"Обновить погоду",{},[this]{m_weather->fetch(m_city->currentText());});
    create(help,"Напоминание (проверить)",{},&MainWindow::reminder);
    create(help,"О программе",{},[this]{QMessageBox::about(this,"Погодный дневник","Версия 1.0\nQt/C++17 • SQLite • Open-Meteo\nТема 21 — дневник наблюдений.\nДанные API: Open-Meteo (open-meteo.com).");});
    auto tool=addToolBar("Основные действия");tool->setMovable(false);tool->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    add->setIcon(QIcon(":/icons/add.svg"));save->setIcon(QIcon(":/icons/save.svg"));search->setIcon(QIcon(":/icons/search.svg"));
    tool->addAction(add);tool->addAction(change);tool->addAction(remove);tool->addSeparator();tool->addAction(save);tool->addAction(search);
}
void MainWindow::refresh() {
    if(!m_model->select()){error(m_model->lastError().text());return;}
    while(m_model->canFetchMore())m_model->fetchMore();
    updateSummary();
}
void MainWindow::updateSummary() {
    Q_ASSERT(m_model && m_filter);
    QList<WeatherEntry> entries;
    double sum=0;
    for(int row=0;row<m_filter->rowCount();++row) {
        auto e=m_model->entry(m_filter->mapToSource(m_filter->index(row,WeatherModel::Date)).row());
        entries.append(e);sum+=e.temperature;
    }
    if(entries.isEmpty())m_stats->setText("0 записей • нет данных");
    else {
        const auto bounds=std::minmax_element(entries.begin(),entries.end(),[](auto &a,auto &b){return a.temperature<b.temperature;});
        m_stats->setText(QString("%1 записей  |  Средняя %2 °C  |  Мин. %3 °C  |  Макс. %4 °C")
                         .arg(entries.size()).arg(sum/entries.size(),0,'f',1).arg(bounds.first->temperature,0,'f',1).arg(bounds.second->temperature,0,'f',1));
    }
    m_chart->setEntries(entries);
    statusBar()->showMessage(QString("Показано %1 из %2  •  SQLite").arg(entries.size()).arg(m_model->rowCount()));
}
WeatherEntry MainWindow::selectedEntry() const {
    const auto i=m_table->currentIndex();
    return i.isValid()?m_model->entry(m_filter->mapToSource(i).row()):WeatherEntry{};
}
void MainWindow::addEntry() {
    WeatherEntry e;e.city=m_city->currentText();e.date=QDate::currentDate();e.condition="Ясно";
    EntryDialog dialog(e,this);if(dialog.exec()==QDialog::Accepted)saveEntry(dialog.entry());
}
void MainWindow::editEntry() {
    auto e=selectedEntry();if(e.id.isEmpty()){inform("Выберите запись.");return;}
    EntryDialog dialog(e,this);if(dialog.exec()==QDialog::Accepted)saveEntry(dialog.entry());
}
void MainWindow::deleteEntry() {
    const auto e=selectedEntry();if(e.id.isEmpty()){inform("Выберите запись.");return;}
    if(QMessageBox::question(this,"Удаление",QString("Удалить наблюдение: %1, %2?").arg(e.city,e.date.toString("dd.MM.yyyy")))!=QMessageBox::Yes)return;
    QString err;if(!m_repository->remove(e.id,err)){error(err);return;}qInfo("Diary entry removed");refresh();inform("Запись удалена");
}
void MainWindow::saveEntry(WeatherEntry e) {
    QString err;if(!m_repository->save(e,err)){error(err);return;}qInfo("Diary entry saved");refresh();inform("Запись сохранена");
}
bool MainWindow::initializeDemo() {
    QString err;if(!m_repository->merge(demoEntries(),err)){error(err);return false;}
    refresh();inform("Добавлены учебные наблюдения");return true;
}
bool MainWindow::backupNow() {
    QString err;const auto rows=m_repository->all(err);
    const auto folder=QDir(m_dataDir).filePath("archives");QDir().mkpath(folder);
    if(!err.isEmpty()||!DiaryIO::write(QDir(folder).filePath("autosave.json"),rows,err)) {error(err);return false;}
    qInfo("Automatic backup saved");inform("Резервная копия сохранена");return true;
}
void MainWindow::exportFile(bool xml) {
    const QString ext=xml?"xml":"json";
    const auto folder=QDir(m_dataDir).filePath("archives");QDir().mkpath(folder);
    auto path=QFileDialog::getSaveFileName(this,"Экспорт наблюдений",QDir(folder).filePath("weather."+ext),xml?"XML (*.xml)":"JSON (*.json)");
    if(path.isEmpty())return;
    if(!path.endsWith("."+ext,Qt::CaseInsensitive))path+="."+ext;
    QString err;auto rows=m_repository->all(err);
    if(!err.isEmpty()||!DiaryIO::write(path,rows,err)){error(err);return;}
    qInfo("Diary exported");inform("Экспорт завершён");
}
void MainWindow::importFile() {
    if(m_importing){inform("Другой импорт ещё выполняется");return;}
    const auto path=QFileDialog::getOpenFileName(this,"Импорт наблюдений",m_dataDir,"Дневник (*.json *.xml)");
    if(!path.isEmpty())startImport(path);
}
void MainWindow::startImport(const QString &path) {
    if(m_importing||m_importThread)return;
    m_importing=true;m_progress->setValue(0);m_progress->show();
    auto thread=new QThread(this);m_importThread=thread;
    auto worker=new ImportWorker;
    worker->moveToThread(thread);
    connect(thread,&QThread::started,worker,[worker,path]{worker->parse(path);});
    connect(worker,&ImportWorker::progressChanged,m_progress,&QProgressBar::setValue,Qt::QueuedConnection);
    connect(worker,&ImportWorker::finished,this,[this](const QList<WeatherEntry>& rows,const QString& errorText){
        m_progress->hide();m_importing=false;
        if(!errorText.isEmpty()){error(errorText);return;}
        QString err;if(!m_repository->merge(rows,err)){error(err);return;}
        qInfo()<<"Imported rows:"<<rows.size();refresh();inform(QString("Импорт: %1 записей").arg(rows.size()));
    },Qt::QueuedConnection);
    connect(worker,&ImportWorker::finished,thread,&QThread::quit);
    connect(thread,&QThread::finished,worker,&QObject::deleteLater);
    connect(thread,&QThread::finished,thread,&QObject::deleteLater);
    thread->start();
}
void MainWindow::showArchives() {
    const auto folder=QDir(m_dataDir).filePath("archives");QDir().mkpath(folder);
    QDialog dialog(this);dialog.setWindowTitle("Архивы дневника");dialog.resize(720,440);
    auto layout=new QVBoxLayout(&dialog);layout->addWidget(new QLabel("JSON/XML-копии: импорт или открытие папки",&dialog));
    auto model=new QFileSystemModel(&dialog);model->setReadOnly(true);model->setFilter(QDir::Files|QDir::NoDotAndDotDot);
    auto tree=new QTreeView(&dialog);tree->setModel(model);tree->setRootIndex(model->setRootPath(folder));layout->addWidget(tree);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Open|QDialogButtonBox::Close,&dialog);layout->addWidget(buttons);
    QString selected;
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{const auto ix=tree->currentIndex();
        if(ix.isValid()&&model->fileInfo(ix).isFile()){selected=model->filePath(ix);dialog.accept();}
    });
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()==QDialog::Accepted&&!selected.isEmpty())startImport(selected);
}
void MainWindow::showSettings() {
    QDialog dialog(this);dialog.setWindowTitle("Настройки");auto form=new QFormLayout(&dialog);
    auto dark=new QCheckBox("Тёмная тема",&dialog);dark->setChecked(m_settings.value("dark",false).toBool());
    auto enable=new QCheckBox("Напоминать сделать наблюдение",&dialog);enable->setChecked(m_settings.value("reminder",false).toBool());
    auto mins=new QSpinBox(&dialog);mins->setRange(MIN_REMINDERS,MAX_REMINDERS);mins->setValue(m_settings.value("reminderMinutes",60).toInt());mins->setSuffix(" мин");
    form->addRow(dark);form->addRow(enable);form->addRow("Интервал",mins);
    auto b=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);form->addRow(b);
    connect(b,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(b,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;
    applyTheme(dark->isChecked());m_settings.setValue("reminder",enable->isChecked());m_settings.setValue("reminderMinutes",mins->value());
    m_reminder.stop();if(enable->isChecked())m_reminder.start(mins->value()*MILLIS_PER_MINUTE);
    m_settings.sync();inform("Настройки сохранены");
}
void MainWindow::showLan() {
    QDialog dialog(this);dialog.setWindowTitle("Обмен по UDP");auto form=new QFormLayout(&dialog);
    auto enabled=new QCheckBox("Включить обнаружение и приём",&dialog);enabled->setChecked(m_udp->port()!=0);
    auto ip=new QLineEdit("127.0.0.1",&dialog);auto port=new QSpinBox(&dialog);port->setRange(1,65535);port->setValue(UdpSync::DEFAULT_PORT);
    auto find=new QPushButton("Найти соседние экземпляры",&dialog);auto send=new QPushButton("Отправить выбранную запись",&dialog);
    form->addRow(enabled);form->addRow("Адрес получателя",ip);form->addRow("Порт",port);form->addRow(find);form->addRow(send);
    form->addRow(new QLabel("Заметка не передаётся. Получатель подтверждает импорт.",&dialog));
    connect(enabled,&QCheckBox::toggled,&dialog,[this,enabled](bool on){if(on&&!m_udp->start())enabled->setChecked(false);else if(!on)m_udp->stop();});
    connect(find,&QPushButton::clicked,&dialog,[this]{m_udp->discover();});
    connect(send,&QPushButton::clicked,&dialog,[this,ip,port]{
        auto e=selectedEntry();QHostAddress addr;
        if(e.id.isEmpty()||!addr.setAddress(ip->text())){inform("Выберите запись и укажите IP.");return;}
        if(QMessageBox::question(this,"UDP","Отправить выбранное наблюдение по указанному адресу без заметки?")==QMessageBox::Yes &&
           m_udp->sendEntry(e,addr,quint16(port->value())))inform("UDP: пакет отправлен");
    });
    dialog.exec();
}
void MainWindow::applyTheme(bool dark) {
    m_settings.setValue("dark",dark);
    QPalette p;
    if(dark) {
        p.setColor(QPalette::Window,QColor("#142431"));p.setColor(QPalette::Base,QColor("#1c3041"));
        p.setColor(QPalette::AlternateBase,QColor("#20384a"));p.setColor(QPalette::Text,QColor("#eaf3f8"));
        p.setColor(QPalette::WindowText,QColor("#eaf3f8"));p.setColor(QPalette::Button,QColor("#223d51"));
        p.setColor(QPalette::ButtonText,QColor("#eaf3f8"));p.setColor(QPalette::Highlight,QColor("#17618a"));
        p.setColor(QPalette::HighlightedText,Qt::white);p.setColor(QPalette::Midlight,QColor("#39546a"));
    } else {
        p.setColor(QPalette::Window,QColor("#f1f6fa"));p.setColor(QPalette::Base,Qt::white);
        p.setColor(QPalette::AlternateBase,QColor("#eff6fa"));p.setColor(QPalette::Text,QColor("#17394e"));
        p.setColor(QPalette::WindowText,QColor("#17394e"));p.setColor(QPalette::Button,Qt::white);
        p.setColor(QPalette::ButtonText,QColor("#17394e"));p.setColor(QPalette::Highlight,QColor("#17618a"));
        p.setColor(QPalette::HighlightedText,Qt::white);p.setColor(QPalette::Midlight,QColor("#dce8f0"));
        p.setColor(QPalette::ToolTipBase,Qt::white);p.setColor(QPalette::ToolTipText,QColor("#17394e"));
    }
    qApp->setPalette(p);
    QFile file(dark?":/styles/dark.qss":":/styles/light.qss");if(file.open(QIODevice::ReadOnly))qApp->setStyleSheet(QString::fromUtf8(file.readAll()));
}
void MainWindow::inform(const QString &s) {
    statusBar()->showMessage(s,Limits::NOTIFY_MS);m_toast->setText(s);m_toast->show();
    // Плавно показываем сообщение и скрываем позже. Таймер не блокирует окно.
    auto fx=new QGraphicsOpacityEffect(m_toast);m_toast->setGraphicsEffect(fx);
    auto group=new QSequentialAnimationGroup(fx);
    auto in=new QPropertyAnimation(fx,"opacity",group);in->setDuration(180);in->setStartValue(0.0);in->setEndValue(1.0);
    auto out=new QPropertyAnimation(fx,"opacity",group);out->setDuration(350);out->setStartValue(1.0);out->setEndValue(0.0);
    group->addAnimation(in);group->addPause(TOAST_PAUSE);group->addAnimation(out);
    connect(group,&QSequentialAnimationGroup::finished,m_toast,&QWidget::hide);
    group->start(QAbstractAnimation::DeleteWhenStopped);
}
void MainWindow::error(const QString &s){qWarning().noquote()<<s;QMessageBox::warning(this,"Ошибка",s);}
void MainWindow::reminder() {
    const QString text="Не забудьте записать сегодняшнюю погоду.";
#ifdef Q_OS_WIN
    if(m_tray&&QSystemTrayIcon::supportsMessages())m_tray->showMessage("Погодный дневник",text);
#else
    qInfo().noquote()<<text;
#endif
    inform(text);
}
void MainWindow::closeEvent(QCloseEvent *event) {
    if(m_importing){inform("Дождитесь окончания импорта.");event->ignore();return;}
    m_settings.setValue("geometry",saveGeometry());m_settings.setValue("city",m_city->currentText());m_settings.sync();
    if(m_ready&&!backupNow() && QMessageBox::question(this,"Резервная копия","Записи уже сохранены в SQLite. Закрыть приложение без резервной копии?")!=QMessageBox::Yes){event->ignore();return;}
    event->accept();
}
