#include "udpsync.h"
#include <QJsonDocument>
#include <QNetworkDatagram>
#include <QUuid>
UdpSync::UdpSync(QObject *parent):QObject(parent),m_instance(QUuid::createUuid().toString()) {
    connect(&m_socket,&QUdpSocket::readyRead,this,&UdpSync::readDatagrams);
}
bool UdpSync::start(quint16 port) {
    stop();
    if(!m_socket.bind(QHostAddress::AnyIPv4,port,QUdpSocket::ShareAddress|QUdpSocket::ReuseAddressHint)) {
        emit message("UDP: "+m_socket.errorString());return false;
    }
    emit message(QString("UDP: порт %1 открыт").arg(m_socket.localPort()));return true;
}
void UdpSync::stop() {m_socket.close();}
bool UdpSync::send(const QJsonObject &obj,const QHostAddress &address,quint16 port) {
    if(m_socket.state()!=QAbstractSocket::BoundState || address.isNull() || port==0) {
        emit message("UDP: проверьте адрес и включите обмен.");return false;
    }
    auto packet=obj;packet.insert("app","WeatherDiary");packet.insert("sender",m_instance);
    const auto bytes=QJsonDocument(packet).toJson(QJsonDocument::Compact);
    if(m_socket.writeDatagram(bytes,address,port)!=bytes.size()) {emit message("UDP: "+m_socket.errorString());return false;}
    return true;
}
void UdpSync::discover() {send({{"type","hello"}},QHostAddress::Broadcast,DEFAULT_PORT);}
bool UdpSync::sendEntry(const WeatherEntry &entry,const QHostAddress &address,quint16 port) {
    auto publicEntry=entry;publicEntry.note.clear();
    return send({{"type","entry"},{"entry",entryToJson(publicEntry)}},address,port);
}
void UdpSync::readDatagrams() {
    while(m_socket.hasPendingDatagrams()) {
        auto dg=m_socket.receiveDatagram();
        const auto o=QJsonDocument::fromJson(dg.data()).object();
        if(o.value("app").toString()!="WeatherDiary"||o.value("sender").toString()==m_instance) continue;
        const auto type=o.value("type").toString();
        if(type=="hello"||type=="reply") {
            emit peerDiscovered(dg.senderAddress().toString());
            if(type=="hello") send({{"type","reply"}},dg.senderAddress(),dg.senderPort());
        } else if(type=="entry") {
            WeatherEntry e;QString err;
            if(entryFromJson(o.value("entry").toObject(),e,err)) emit entryReceived(e,dg.senderAddress().toString());
            else emit message("UDP: некорректная запись.");
        }
    }
}
