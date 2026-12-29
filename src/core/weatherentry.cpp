#include "weatherentry.h"
#include <QUuid>
#include <QRegularExpression>
#include <cmath>

QStringList conditions() {
    return {"Ясно", "Переменная облачность", "Облачно", "Туман", "Дождь", "Снег", "Гроза"};
}

QString EntryValidator::validate(const WeatherEntry &e) {
    if (!e.date.isValid() || e.date > QDate::currentDate()) return "Укажите корректную дату наблюдения.";
    if (e.city.trimmed().isEmpty() || e.city.size() > Limits::MAX_CITY)
        return "Введите название города.";
    if (!std::isfinite(e.temperature) || e.temperature < Limits::MIN_TEMP || e.temperature > Limits::MAX_TEMP)
        return "Температура должна быть от −90 до +60 °C.";
    if (e.humidity < 0 || e.humidity > Limits::MAX_HUMIDITY) return "Влажность должна быть от 0 до 100%.";
    if (!std::isfinite(e.wind) || e.wind < 0 || e.wind > Limits::MAX_WIND) return "Некорректная скорость ветра.";
    if (!conditions().contains(e.condition)) return "Выберите описание погоды.";
    if (e.note.size() > Limits::MAX_NOTE || e.source.size() > Limits::MAX_CITY) return "Слишком длинный текст.";
    if (QUuid(e.id).isNull()) return "Некорректный идентификатор записи.";
    return {};
}

void EntryValidator::check(const WeatherEntry &entry) {
    const auto error = validate(entry);
    emit resultReady(error.isEmpty(), error);
}

QString wmoCondition(int code) {
    if (code == 0) return "Ясно";
    if (code <= 2) return "Переменная облачность";
    if (code == 3) return "Облачно";
    if (code <= 48) return "Туман";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return "Снег";
    if (code >= 95) return "Гроза";
    return "Дождь";
}

QJsonObject entryToJson(const WeatherEntry &e) {
    return {{"id",e.id},{"date",e.date.toString(Qt::ISODate)},{"city",e.city},
            {"temperature",e.temperature},{"humidity",e.humidity},{"wind",e.wind},
            {"condition",e.condition},{"note",e.note},{"source",e.source}};
}

bool entryFromJson(const QJsonObject &o, WeatherEntry &e, QString &error) {
    for (const auto &k : {"id","date","city","condition","note","source"}) {
        if (!o.value(k).isString()) { error = QString("Ожидалась строка: %1").arg(k); return false; }
    }
    for (const auto &k : {"temperature","humidity","wind"}) {
        if (!o.value(k).isDouble()) { error = QString("Ожидалось число: %1").arg(k); return false; }
    }
    double humidity = o.value("humidity").toDouble();
    if (humidity < 0 || humidity > Limits::MAX_HUMIDITY || std::floor(humidity) != humidity) {
        error = "Некорректная влажность."; return false;
    }
    e = {o.value("id").toString(), QDate::fromString(o.value("date").toString(),Qt::ISODate),
         o.value("city").toString(),o.value("temperature").toDouble(),int(humidity),
         o.value("wind").toDouble(),o.value("condition").toString(),o.value("note").toString(),o.value("source").toString()};
    error = EntryValidator::validate(e);
    return error.isEmpty();
}

QList<WeatherEntry> demoEntries() {
    const QList<double> temps{1.5, 3.0, -1.0, -3.2, 0.5, 4.0, 2.2};
    QList<WeatherEntry> result;
    for (qsizetype i=0;i<temps.size();++i) {
        WeatherEntry e;
        e.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        e.date = QDate::currentDate().addDays(i-temps.size());
        e.city = "Ставрополь"; e.temperature=temps[i];
        e.humidity=65+int(i)*3; e.wind=3.0+double(i)/2;
        e.condition=conditions()[i%conditions().size()];
        e.source="Демо"; e.note="Учебный пример, не фактическая погода";
        result.append(e);
    }
    return result;
}
