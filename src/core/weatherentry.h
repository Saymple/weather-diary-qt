#pragma once
#include <QDate>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QObject>

// Одна запись дневника. Единицы хранятся одинаково для всех ОС.
struct WeatherEntry {
    QString id;
    QDate date;
    QString city;
    double temperature = 0;
    int humidity = 50;
    double wind = 0;
    QString condition;
    QString note;
    QString source = QStringLiteral("Вручную");
};
Q_DECLARE_METATYPE(WeatherEntry)
Q_DECLARE_METATYPE(QList<WeatherEntry>)

namespace Limits {
constexpr double MIN_TEMP = -90.0;
constexpr double MAX_TEMP = 60.0;
constexpr int MAX_HUMIDITY = 100;
constexpr double MAX_WIND = 200.0;
constexpr int MAX_CITY = 100;
constexpr int MAX_NOTE = 2000;
constexpr int MAX_FILE_BYTES = 50 * 1024 * 1024;
constexpr int AUTOSAVE_MS = 60 * 1000;
constexpr int NETWORK_TIMEOUT_MS = 12000;
constexpr int CACHE_SECONDS = 3600;
constexpr int NOTIFY_MS = 3000;
}

// Проверка бизнес-правил не зависит от окна.
class EntryValidator : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    static QString validate(const WeatherEntry &entry);
public slots:
    void check(const WeatherEntry &entry);
signals:
    void resultReady(bool valid, const QString &error);
};

QStringList conditions();
QString wmoCondition(int code);
QJsonObject entryToJson(const WeatherEntry &entry);
bool entryFromJson(const QJsonObject &obj, WeatherEntry &entry, QString &error);
QList<WeatherEntry> demoEntries();
