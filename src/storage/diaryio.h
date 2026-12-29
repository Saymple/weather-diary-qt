#pragma once
#include "core/weatherentry.h"
#include <QMutex>

// JSON/XML с версией формата, атомарная запись и строгая проверка импорта.
class DiaryIO {
public:
    static bool write(const QString &path,const QList<WeatherEntry>& entries,QString &error);
    static bool read(const QString &path,QList<WeatherEntry>& entries,QString &error);
    static QByteArray encode(const QList<WeatherEntry>& entries);
    static bool decode(const QByteArray &bytes,QList<WeatherEntry>& entries,QString &error);
    static bool decodeXml(const QByteArray &bytes,QList<WeatherEntry>& entries,QString &error);
};

// Рабочий объект читает файл вне GUI-потока.
class ImportWorker : public QObject {
    Q_OBJECT
public:
    int progress() const;
public slots:
    void parse(const QString &path);
signals:
    void progressChanged(int value);
    void finished(const QList<WeatherEntry>& entries, const QString &error);
private:
    void setProgress(int value);
    mutable QMutex m_mutex;
    int m_progress=0;
};
