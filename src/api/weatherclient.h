#pragma once
#include "core/weatherentry.h"
#include <QNetworkAccessManager>
#include <QUrl>
#include <QPointer>
#include <QDateTime>

// HTTP-клиент Open-Meteo. Запрос города, запрос погоды, локальный кэш.
class WeatherClient : public QObject {
    Q_OBJECT
public:
    explicit WeatherClient(QString cacheDirectory,QObject *parent=nullptr);
    void fetch(const QString &city);
    void loadCache(const QString &city,const QString &reason={});
    static bool parseCurrent(const QByteArray &data,const QString &city,WeatherEntry &entry,QString &error);
signals:
    void busyChanged(bool busy);
    void weatherReady(const WeatherEntry &entry,const QString &details);
    void errorOccurred(const QString &error);
private:
    void request(const QUrl &url,std::function<void(QByteArray)> callback);
    void fetchCoordinates(const QString &city,double latitude,double longitude);
    void failure(const QString &message);
    QString cachePath(const QString &city) const;
    QNetworkAccessManager m_manager;
    QString m_directory;
    QString m_city;
    bool m_busy=false;
};
