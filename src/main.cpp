#include "windows/mainwindow.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QMutex>
#include <QMutexLocker>
#include <QDateTime>
#include <QTimer>
#include <QMessageBox>
#include <cstdio>

namespace {
QString logPath;
QMutex logMutex;
constexpr qint64 MAX_LOG_BYTES=1024*1024;
void messageHandler(QtMsgType type,const QMessageLogContext &,const QString &message) {
    QMutexLocker lock(&logMutex);
    QFile file(logPath);
    if(file.size()>MAX_LOG_BYTES) {QFile::remove(logPath+".1");file.rename(logPath+".1");file.setFileName(logPath);}
    const char *level="INFO";
    switch(type){case QtDebugMsg:level="DEBUG";break;case QtWarningMsg:level="WARN";break;
        case QtCriticalMsg:level="ERROR";break;case QtFatalMsg:level="FATAL";break;default:break;}
    const auto text=QString("%1 [%2] %3\n").arg(QDateTime::currentDateTime().toString(Qt::ISODate),QString::fromLatin1(level),message);
    if(file.open(QIODevice::WriteOnly|QIODevice::Append))file.write(text.toUtf8());
    fprintf(stderr,"%s",text.toUtf8().constData());
}
}
int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setApplicationName("WeatherDiary");app.setOrganizationName("WeatherDiary");app.setApplicationVersion("1.0");
    app.setStyle("Fusion");
    QCommandLineParser parser;parser.setApplicationDescription("Погодный дневник");parser.addHelpOption();parser.addVersionOption();
    QCommandLineOption data("data-dir","Каталог данных для отдельного профиля","path");
    QCommandLineOption demo("demo","Добавить учебные наблюдения при пустой базе.");
    QCommandLineOption screenshot("screenshot","Сохранить реальный снимок окна и завершить.","file");
    QCommandLineOption smoke("smoke","Запустить окно, проверить БД и завершить.");
    parser.addOptions({data,demo,screenshot,smoke});parser.process(app);
    const QString dir=parser.isSet(data)?parser.value(data):QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if(!QDir().mkpath(dir)){QMessageBox::critical(nullptr,"Ошибка","Не удалось создать каталог данных.");return 1;}
    logPath=QDir(dir).filePath("log.txt");
    qInstallMessageHandler(messageHandler);
    const bool existing=QFile::exists(QDir(dir).filePath("diary.sqlite"));
    MainWindow window(dir);if(!window.ready())return 2;
    if(parser.isSet(demo)&&!existing) {
        // Demo-профиль создаётся только при явном параметре, обычные записи не меняются.
        if(!window.initializeDemo())return 3;
    }
    window.show();
    if(parser.isSet(screenshot)||parser.isSet(smoke)) {
        QTimer::singleShot(1000,&window,[&]{
            bool ok=window.backupNow();
            if(parser.isSet(screenshot))ok=window.grab().save(parser.value(screenshot))&&ok;
            app.exit(ok?0:4);
        });
    }
    return app.exec();
}
