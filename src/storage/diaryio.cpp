#include "diaryio.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QMutexLocker>
#include <QSet>
#include <QThread>

QByteArray DiaryIO::encode(const QList<WeatherEntry>& rows) {
    QJsonArray array;
    for(const auto &e:rows) array.append(entryToJson(e));
    return QJsonDocument(QJsonObject{{"formatVersion",1},{"entries",array}}).toJson();
}

bool DiaryIO::decode(const QByteArray &bytes,QList<WeatherEntry>& rows,QString &error) {
    QJsonParseError pe;
    const auto doc=QJsonDocument::fromJson(bytes,&pe);
    if(pe.error!=QJsonParseError::NoError || !doc.isObject() ||
       doc.object().value("formatVersion").toInt()!=1 || !doc.object().value("entries").isArray()) {
        error="Неверный формат JSON."; return false;
    }
    QList<WeatherEntry> loaded;
    QSet<QString> ids;
    for(const auto &v:doc.object().value("entries").toArray()) {
        WeatherEntry e;
        if(!v.isObject() || !entryFromJson(v.toObject(),e,error)) {
            if(error.isEmpty()) error="Некорректная запись.";
            return false;
        }
        if(ids.contains(e.id)) { error="В файле повторяется ID."; return false; }
        ids.insert(e.id); loaded.append(e);
    }
    rows=loaded; error.clear(); return true;
}

bool DiaryIO::write(const QString &path,const QList<WeatherEntry>& rows,QString &error) {
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)) { error=file.errorString(); return false; }
    if(QFileInfo(path).suffix().compare("xml",Qt::CaseInsensitive)==0) {
        QXmlStreamWriter x(&file);
        x.setAutoFormatting(true); x.writeStartDocument(); x.writeStartElement("weatherDiary");
        x.writeAttribute("formatVersion","1");
        for(const auto &e:rows) {
            x.writeStartElement("entry");
            const auto o=entryToJson(e);
            for(auto it=o.begin();it!=o.end();++it) {
                const auto v=it.value();
                x.writeTextElement(it.key(),v.isDouble()?QString::number(v.toDouble(),'g',17):v.toString());
            }
            x.writeEndElement();
        }
        x.writeEndElement(); x.writeEndDocument();
        if(x.hasError()) { error="Ошибка записи XML."; return false; }
    } else {
        const auto data=encode(rows);
        if(file.write(data)!=data.size()) { error=file.errorString(); return false; }
    }
    if(!file.commit()) { error=file.errorString(); return false; }
    error.clear(); return true;
}

bool DiaryIO::read(const QString &path,QList<WeatherEntry>& rows,QString &error) {
    error.clear();
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) { error=file.errorString(); return false; }
    if(file.size()>Limits::MAX_FILE_BYTES) { error="Файл больше 50 МБ."; return false; }
    const QByteArray bytes=file.readAll();
    if(file.error()!=QFile::NoError){error=file.errorString();return false;}
    return QFileInfo(path).suffix().compare("xml",Qt::CaseInsensitive)==0?decodeXml(bytes,rows,error):decode(bytes,rows,error);
}

bool DiaryIO::decodeXml(const QByteArray &bytes,QList<WeatherEntry>& rows,QString &error) {
    error.clear();
    QXmlStreamReader x(bytes);
    if(!x.readNextStartElement() || x.name()!=QStringLiteral("weatherDiary") ||
       x.attributes().value("formatVersion")!=QStringLiteral("1")) {
        error="Неверный формат XML."; return false;
    }
    QJsonArray objects;
    const QSet<QString> valid{"id","date","city","temperature","humidity","wind","condition","note","source"};
    while(x.readNextStartElement()) {
        if(x.name()!=QStringLiteral("entry")) { error="Ожидалась запись entry."; return false; }
        QJsonObject o;
        while(x.readNextStartElement()) {
            const QString k=x.name().toString();
            if(!valid.contains(k)||o.contains(k)) { error="Недопустимое поле XML."; return false; }
            const auto v=x.readElementText(QXmlStreamReader::ErrorOnUnexpectedElement);
            if(k=="temperature"||k=="humidity"||k=="wind") {
                bool ok=false; const double n=v.toDouble(&ok);
                if(!ok) { error="Неверное число в XML."; return false; }
                o.insert(k,n);
            } else o.insert(k,v);
        }
        objects.append(o);
    }
    while(!x.atEnd()) x.readNext();
    if(x.hasError()) { error=x.errorString();return false; }
    return decode(QJsonDocument(QJsonObject{{"formatVersion",1},{"entries",objects}}).toJson(),rows,error);
}

int ImportWorker::progress() const { QMutexLocker lock(&m_mutex); return m_progress; }
void ImportWorker::setProgress(int value) {
    { QMutexLocker lock(&m_mutex); m_progress=value; }
    emit progressChanged(value);
}
void ImportWorker::parse(const QString &path) {
    setProgress(0);
    QList<WeatherEntry> rows; QString error;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){emit finished(rows,file.errorString());return;}
    const qint64 size=file.size();
    if(size>Limits::MAX_FILE_BYTES){emit finished(rows,"Файл больше 50 МБ.");return;}
    QByteArray bytes;
    constexpr int CHUNK_BYTES=64*1024;
    constexpr int READ_PROGRESS=75;
    while(!file.atEnd()) {
        auto chunk=file.read(CHUNK_BYTES);
        if(chunk.isEmpty() && file.error()!=QFile::NoError){emit finished(rows,file.errorString());return;}
        bytes.append(chunk);
        if(bytes.size()>Limits::MAX_FILE_BYTES){emit finished(rows,"Файл больше 50 МБ.");return;}
        if(size>0)setProgress(int(bytes.size()*READ_PROGRESS/size));
        if(QThread::currentThread()->isInterruptionRequested()){emit finished(rows,"Импорт отменён.");return;}
    }
    setProgress(80);
    const bool success=QFileInfo(path).suffix().compare("xml",Qt::CaseInsensitive)==0
        ?DiaryIO::decodeXml(bytes,rows,error):DiaryIO::decode(bytes,rows,error);
    setProgress(success?100:0);
    emit finished(rows,error);
}
