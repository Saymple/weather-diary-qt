#include "weatherclient.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QJsonArray>
#include <QCryptographicHash>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QUuid>
#include <cmath>

WeatherClient::WeatherClient(QString cacheDirectory,QObject *parent)
  :QObject(parent),m_directory(std::move(cacheDirectory)) { QDir().mkpath(m_directory); }

QString WeatherClient::cachePath(const QString &city) const {
    const auto key=QCryptographicHash::hash(city.trimmed().toCaseFolded().toUtf8(),QCryptographicHash::Sha256).toHex();
    return QDir(m_directory).filePath(QString::fromLatin1(key)+".json");
}

bool WeatherClient::parseCurrent(const QByteArray &data,const QString &city,WeatherEntry &entry,QString &error) {
    QJsonParseError pe;
    const auto d=QJsonDocument::fromJson(data,&pe);
    const auto c=d.object().value("current").toObject();
    for(const auto &key:{"temperature_2m","relative_humidity_2m","wind_speed_10m","weather_code"}) {
        if(!c.value(key).isDouble()) {error="API не вернуло нужные поля.";return false;}
    }
    const int code=c.value("weather_code").toInt(-1);
    if(pe.error!=QJsonParseError::NoError || code<0 || code>99 || !c.value("time").isString()) {
        error="Неверный ответ погодного API."; return false;
    }
    const double humidity=c.value("relative_humidity_2m").toDouble();
    if(humidity<0||humidity>Limits::MAX_HUMIDITY) {error="Некорректная влажность API.";return false;}
    entry={QUuid::createUuid().toString(QUuid::WithoutBraces),
           QDate::fromString(c.value("time").toString().left(10),Qt::ISODate),city,
           c.value("temperature_2m").toDouble(),int(std::round(humidity)),
           c.value("wind_speed_10m").toDouble(),wmoCondition(code),"","Open-Meteo"};
    error=EntryValidator::validate(entry);
    return error.isEmpty();
}

void WeatherClient::request(const QUrl &url,std::function<void(QByteArray)> callback) {
    QNetworkRequest req(url);
    req.setTransferTimeout(Limits::NETWORK_TIMEOUT_MS);
    auto reply=m_manager.get(req);
    connect(reply,&QNetworkReply::finished,this,[this,reply,callback=std::move(callback)] {
        const auto error=reply->error(); const auto detail=reply->errorString();
        const auto status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto bytes=reply->readAll(); reply->deleteLater();
        if(error!=QNetworkReply::NoError || status!=200) {
            failure(QString("HTTP %1: %2").arg(status).arg(detail)); return;
        }
        callback(bytes);
    });
}

void WeatherClient::fetch(const QString &city) {
    if(m_busy) return;
    if(city.trimmed().isEmpty() || city.size()>Limits::MAX_CITY) {emit errorOccurred("Введите название города.");return;}
    m_city=city.trimmed(); m_busy=true; emit busyChanged(true);
    // Для популярных городов координаты известны заранее; остальные ищем по API.
    const auto name=m_city.toCaseFolded();
    if(name=="ставрополь"||name=="stavropol") {fetchCoordinates("Ставрополь",45.0448,41.9691);return;}
    if(name=="москва"||name=="moscow") {fetchCoordinates("Москва",55.7558,37.6173);return;}
    if(name=="санкт-петербург"||name=="saint petersburg") {fetchCoordinates("Санкт-Петербург",59.9343,30.3351);return;}
    QUrl url("https://geocoding-api.open-meteo.com/v1/search");
    QUrlQuery q; q.addQueryItem("name",m_city);q.addQueryItem("count","1");q.addQueryItem("language","ru");url.setQuery(q);
    request(url,[this](const QByteArray &bytes) {
        const auto list=QJsonDocument::fromJson(bytes).object().value("results").toArray();
        if(list.isEmpty()) {failure("Город не найден.");return;}
        const auto o=list.first().toObject();
        if(!o.value("latitude").isDouble()||!o.value("longitude").isDouble()) {failure("Нет координат города.");return;}
        const QString label=o.value("name").toString()+", "+o.value("country").toString();
        fetchCoordinates(label,o.value("latitude").toDouble(),o.value("longitude").toDouble());
    });
}

void WeatherClient::fetchCoordinates(const QString &city,double latitude,double longitude) {
    QUrl url("https://api.open-meteo.com/v1/forecast");
    QUrlQuery q; q.addQueryItem("latitude",QString::number(latitude,'f',4));
    q.addQueryItem("longitude",QString::number(longitude,'f',4));
    q.addQueryItem("current","temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m");
    q.addQueryItem("timezone","auto"); url.setQuery(q);
    request(url,[this,city](const QByteArray &bytes) {
        WeatherEntry entry;QString error;
        if(!parseCurrent(bytes,city,entry,error)) {failure(error);return;}
        const auto stamp=QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        QSaveFile file(cachePath(m_city));
        const auto payload=QJsonDocument(QJsonObject{{"cachedAt",stamp},{"entry",entryToJson(entry)},
                   {"apiResponse",QJsonDocument::fromJson(bytes).object()}}).toJson();
        if(!file.open(QIODevice::WriteOnly)||file.write(payload)!=payload.size()||!file.commit())
            emit errorOccurred("Погода получена, но кэш сохранить не удалось.");
        m_busy=false;emit busyChanged(false);
        emit weatherReady(entry,"Сеть • Open-Meteo • "+QDateTime::currentDateTime().toString("dd.MM.yyyy HH:mm"));
    });
}
void WeatherClient::failure(const QString &message) {
    m_busy=false;emit busyChanged(false);loadCache(m_city,message);
}
void WeatherClient::loadCache(const QString &city,const QString &reason) {
    QFile f(cachePath(city));
    if(!f.open(QIODevice::ReadOnly)) {emit errorOccurred(reason.isEmpty()?"Кэша для города пока нет.":reason+" • кэша нет.");return;}
    const auto o=QJsonDocument::fromJson(f.readAll()).object();
    WeatherEntry entry;QString error;
    const auto stamp=QDateTime::fromString(o.value("cachedAt").toString(),Qt::ISODate);
    if(!stamp.isValid()||!entryFromJson(o.value("entry").toObject(),entry,error)) {
        emit errorOccurred("Повреждённый кэш.");return;
    }
    const auto age=stamp.secsTo(QDateTime::currentDateTimeUtc());
    const QString state=(age>=0&&age<=Limits::CACHE_SECONDS)?"свежий":"устарел";
    entry.source="Кэш Open-Meteo";
    emit weatherReady(entry,QString("Из кэша (%1) • %2%3").arg(state,stamp.toLocalTime().toString("dd.MM.yyyy HH:mm"),
                                      reason.isEmpty()?QString():QString(" • %1").arg(reason)));
}
