#pragma once
#include "core/weatherentry.h"
#include <QUdpSocket>

// Обнаружение соседних дневников и обмен отдельными наблюдениями.
class UdpSync : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 DEFAULT_PORT=45454;
    explicit UdpSync(QObject *parent=nullptr);
    bool start(quint16 port=DEFAULT_PORT);
    void stop();
    void discover();
    bool sendEntry(const WeatherEntry &entry,const QHostAddress &address,quint16 port=DEFAULT_PORT);
    quint16 port() const { return m_socket.localPort(); }
signals:
    void peerDiscovered(const QString &address);
    void entryReceived(const WeatherEntry &entry,const QString &address);
    void message(const QString &message);
private:
    bool send(const QJsonObject &o,const QHostAddress &address,quint16 port);
    void readDatagrams();
    QUdpSocket m_socket;
    QString m_instance;
};
