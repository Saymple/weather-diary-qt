#include "repository.h"
#include <QSqlError>
#include <QUuid>

DiaryRepository::DiaryRepository(const QString &path):m_path(path),m_connection(QUuid::createUuid().toString()) {}
DiaryRepository::~DiaryRepository() {
    m_database.close();
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connection);
}

bool DiaryRepository::open(QString &error) {
    error.clear();
    m_database = QSqlDatabase::addDatabase("QSQLITE", m_connection);
    m_database.setDatabaseName(m_path);
    if (!m_database.open()) { error=m_database.lastError().text(); return false; }
    QSqlQuery q(m_database);
    if (!q.exec("CREATE TABLE IF NOT EXISTS entries("
                "id TEXT PRIMARY KEY, date TEXT NOT NULL, city TEXT NOT NULL,"
                "temperature REAL NOT NULL CHECK(temperature BETWEEN -90 AND 60),"
                "humidity INTEGER NOT NULL CHECK(humidity BETWEEN 0 AND 100),"
                "wind REAL NOT NULL CHECK(wind BETWEEN 0 AND 200),"
                "condition TEXT NOT NULL, note TEXT NOT NULL, source TEXT NOT NULL)")) {
        error=q.lastError().text(); return false;
    }
    return true;
}

bool DiaryRepository::save(const WeatherEntry &e, QString &error) {
    error=EntryValidator::validate(e);
    if (!error.isEmpty()) return false;
    QSqlQuery q(m_database);
    // Параметры передаются отдельно от SQL, поэтому текст заметки не меняет запрос.
    q.prepare("INSERT INTO entries VALUES(?,?,?,?,?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET "
              "date=excluded.date,city=excluded.city,temperature=excluded.temperature,"
              "humidity=excluded.humidity,wind=excluded.wind,condition=excluded.condition,"
              "note=excluded.note,source=excluded.source");
    for (const auto &v : QList<QVariant>{e.id,e.date.toString(Qt::ISODate),e.city.trimmed(),e.temperature,
                                       e.humidity,e.wind,e.condition,e.note,e.source}) q.addBindValue(v);
    if (!q.exec()) { error=q.lastError().text(); return false; }
    return true;
}

bool DiaryRepository::remove(const QString &id, QString &error) {
    error.clear();
    QSqlQuery q(m_database);
    q.prepare("DELETE FROM entries WHERE id=?"); q.addBindValue(id);
    if (!q.exec()) { error=q.lastError().text(); return false; }
    if (q.numRowsAffected()!=1) { error="Запись не найдена."; return false; }
    return true;
}

bool DiaryRepository::merge(const QList<WeatherEntry> &entries, QString &error) {
    error.clear();
    // Импорт атомарен: либо весь файл, либо ни одной записи.
    if (!m_database.transaction()) { error=m_database.lastError().text(); return false; }
    for (const auto &e : entries) {
        if (!save(e,error)) { m_database.rollback(); return false; }
    }
    if (!m_database.commit()) { error=m_database.lastError().text(); m_database.rollback(); return false; }
    return true;
}

QList<WeatherEntry> DiaryRepository::all(QString &error) const {
    error.clear();
    QSqlQuery q(m_database);
    if (!q.exec("SELECT id,date,city,temperature,humidity,wind,condition,note,source FROM entries ORDER BY date,id")) {
        error=q.lastError().text(); return {};
    }
    QList<WeatherEntry> rows;
    while(q.next()) rows.append({q.value(0).toString(),QDate::fromString(q.value(1).toString(),Qt::ISODate),
          q.value(2).toString(),q.value(3).toDouble(),q.value(4).toInt(),q.value(5).toDouble(),
          q.value(6).toString(),q.value(7).toString(),q.value(8).toString()});
    return rows;
}
