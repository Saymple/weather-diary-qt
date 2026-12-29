#pragma once
#include "core/weatherentry.h"
#include <QSqlDatabase>
#include <QSqlQuery>

// SQLite: соединение и операции с записями. UI не выполняет SQL.
class DiaryRepository {
public:
    explicit DiaryRepository(const QString &path);
    ~DiaryRepository();
    DiaryRepository(const DiaryRepository&) = delete;
    DiaryRepository& operator=(const DiaryRepository&) = delete;
    bool open(QString &error);
    bool save(const WeatherEntry &entry, QString &error);
    bool remove(const QString &id, QString &error);
    bool merge(const QList<WeatherEntry> &entries, QString &error);
    QList<WeatherEntry> all(QString &error) const;
    QSqlDatabase database() const { return m_database; }
private:
    QString m_path;
    QString m_connection;
    QSqlDatabase m_database;
};
