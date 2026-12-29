#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QApplication>
#include <QSignalSpy>
#include <QThread>
#include <QTableView>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QDialog>
#include <QLineEdit>
#include <QAbstractItemModel>
#include "core/weatherentry.h"
#include "storage/repository.h"
#include "storage/diaryio.h"
#include "models/weathermodel.h"
#include "api/weatherclient.h"
#include "network/udpsync.h"
#include "windows/mainwindow.h"

class DiaryTests:public QObject {
    Q_OBJECT
private slots:
    void validation() {
        auto e=demoEntries().first();QVERIFY(EntryValidator::validate(e).isEmpty());
        e.city.clear();QVERIFY(!EntryValidator::validate(e).isEmpty());
        e.city="Москва";e.temperature=100;QVERIFY(!EntryValidator::validate(e).isEmpty());
        e.temperature=10;e.humidity=-1;QVERIFY(!EntryValidator::validate(e).isEmpty());
    }
    void jsonRoundtrip() {
        auto initial=demoEntries();QList<WeatherEntry> out;QString err;
        QVERIFY2(DiaryIO::decode(DiaryIO::encode(initial),out,err),qPrintable(err));
        QCOMPARE(out.size(),initial.size());
        for(qsizetype i=0;i<out.size();++i)QCOMPARE(entryToJson(out[i]),entryToJson(initial[i]));
        auto before=out;
        QVERIFY(!DiaryIO::decode("{bad",out,err));QCOMPARE(out.size(),before.size());
    }
    void xmlRoundtrip() {
        QTemporaryDir d;QString err;auto initial=demoEntries();initial[0].note="Кавычки \" & < >\nстрока";QList<WeatherEntry> out;
        auto path=d.filePath("test.xml");
        QVERIFY2(DiaryIO::write(path,initial,err),qPrintable(err));
        QVERIFY2(DiaryIO::read(path,out,err),qPrintable(err));
        QCOMPARE(out.size(),initial.size());
        for(qsizetype i=0;i<out.size();++i)QCOMPARE(entryToJson(out[i]),entryToJson(initial[i]));
    }
    void storageCrud() {
        QTemporaryDir d;auto path=d.filePath("test.sqlite");QString err;auto e=demoEntries().first();
        {
            DiaryRepository r(path);QVERIFY2(r.open(err),qPrintable(err));QVERIFY(r.save(e,err));
            e.note="Новая заметка";QVERIFY(r.save(e,err));auto rows=r.all(err);QCOMPARE(rows.size(),1);
            QCOMPARE(rows.first().note,e.note);
            auto invalid=e;invalid.temperature=1000;auto other=demoEntries().last();
            QVERIFY(!r.merge({other,invalid},err));QCOMPARE(r.all(err).size(),1);
        }
        {
            DiaryRepository r(path);QVERIFY(r.open(err));QCOMPARE(r.all(err).first().note,e.note);
            QVERIFY(r.remove(e.id,err));QCOMPARE(r.all(err).size(),0);
        }
    }
    void modelFilterSort() {
        QTemporaryDir d;QString err;DiaryRepository r(d.filePath("test.sqlite"));QVERIFY(r.open(err));
        auto rows=demoEntries();QVERIFY(r.merge(rows,err));
        WeatherModel m(r.database());WeatherFilter f;f.setSourceModel(&m);
        QCOMPARE(m.rowCount(),rows.size());f.setSearch("Ставрополь");QCOMPARE(f.rowCount(),rows.size());
        f.setSearch("Неведомый город");QCOMPARE(f.rowCount(),0);f.setSearch("");
        f.setCondition("Ясно");QCOMPARE(f.rowCount(),1);f.setCondition("");
        f.sort(WeatherModel::Temperature,Qt::AscendingOrder);
        for(int i=1;i<f.rowCount();++i) QVERIFY(f.index(i-1,WeatherModel::Temperature).data().toDouble()<=f.index(i,WeatherModel::Temperature).data().toDouble());
        const auto row=m.entry(0);QVERIFY(m.setData(m.index(0,WeatherModel::Note),"Новая",Qt::EditRole));
        auto stored=r.all(err);bool found=false;for(auto e:stored)if(e.id==row.id)found=e.note=="Новая";QVERIFY(found);
    }
    void apiParsing() {
        const auto date=QDate::currentDate().toString(Qt::ISODate);
        auto json=QString(R"({"current":{"time":"%1T12:00","temperature_2m":3.5,"relative_humidity_2m":90,"wind_speed_10m":10,"weather_code":71}})").arg(date).toUtf8();
        WeatherEntry e;QString err;QVERIFY2(WeatherClient::parseCurrent(json,"Москва",e,err),qPrintable(err));
        QCOMPARE(e.temperature,3.5);QCOMPARE(e.condition,QString("Снег"));QVERIFY(!WeatherClient::parseCurrent("{}", "Москва",e,err));
    }
    void liveHttpOptional() {
        if(qEnvironmentVariable("DIARY_LIVE_HTTP")!="1")QSKIP("Optional real Open-Meteo request");
        QTemporaryDir d;WeatherClient client(d.path());QSignalSpy spy(&client,&WeatherClient::weatherReady);
        client.fetch("Москва");QVERIFY2(spy.wait(30000),"Network API did not return valid weather");
        auto row=qvariant_cast<WeatherEntry>(spy.at(0).at(0));QCOMPARE(row.source,QString("Open-Meteo"));
        client.loadCache("Москва");QCOMPARE(spy.count(),2);
        QCOMPARE(qvariant_cast<WeatherEntry>(spy.at(1).at(0)).source,QString("Кэш Open-Meteo"));
        qInfo().noquote()<<"HTTP and cache verified:"<<row.city<<row.temperature<<row.date;
    }
    void backgroundImport() {
        QTemporaryDir d; auto path=d.filePath("sample.json"); QString err;
        QVERIFY(DiaryIO::write(path,demoEntries(),err));QThread t;auto w=new ImportWorker;
        w->moveToThread(&t);
        QSignalSpy spy(w,&ImportWorker::finished),progress(w,&ImportWorker::progressChanged);
        connect(&t,&QThread::started,w,[w,path]{w->parse(path);});
        connect(w,&ImportWorker::finished,&t,&QThread::quit,Qt::DirectConnection);
        connect(&t,&QThread::finished,w,&QObject::deleteLater);
        t.start();bool result=spy.wait(5000);t.quit();t.wait();
        QVERIFY(result);QCOMPARE(spy.count(),1);QVERIFY(progress.count()>=3);
        QCOMPARE(qvariant_cast<QList<WeatherEntry>>(spy.at(0).at(0)).size(),7);
    }
    void udpLoopback() {
        UdpSync first,second;QVERIFY(first.start(0));QVERIFY(second.start(0));QSignalSpy spy(&second,&UdpSync::entryReceived);
        QVERIFY(first.sendEntry(demoEntries().first(),QHostAddress::LocalHost,second.port()));QVERIFY(spy.wait(3000));
        auto e=qvariant_cast<WeatherEntry>(spy.at(0).at(0));QCOMPARE(e.city,QString("Ставрополь"));QVERIFY(e.note.isEmpty());first.stop();second.stop();
    }
    void uiCrud() {
        QTemporaryDir d;MainWindow window(d.path());QVERIFY(window.ready());window.show();QTest::qWait(50);
        auto table=window.findChild<QTableView*>("diaryTable");QVERIFY(table);
        QPushButton *add=nullptr,*edit=nullptr,*remove=nullptr;
        for(auto b:window.findChildren<QPushButton*>()) {
            if(b->text()=="+ Новая запись")add=b;
            if(b->text()=="Изменить")edit=b;
            if(b->text()=="Удалить")remove=b;
        }
        QVERIFY(add&&edit&&remove);
        QTimer::singleShot(20,&window,[]{
            auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            auto city=dialog->findChild<QLineEdit*>("entryCity");
            if(city)city->setText("Москва");
            auto buttons=dialog->findChild<QDialogButtonBox*>();
            if(buttons)buttons->button(QDialogButtonBox::Save)->click();
            else dialog->reject();
        });
        QTest::mouseClick(add,Qt::LeftButton);QCOMPARE(table->model()->rowCount(),1);
        table->selectRow(0);table->setCurrentIndex(table->model()->index(0,WeatherModel::City));
        QTimer::singleShot(20,&window,[]{
            auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            auto city=dialog->findChild<QLineEdit*>("entryCity");
            if(city)city->setText("Ставрополь");
            auto buttons=dialog->findChild<QDialogButtonBox*>();
            if(buttons)buttons->button(QDialogButtonBox::Save)->click();
            else dialog->reject();
        });
        QTest::mouseClick(edit,Qt::LeftButton);
        QCOMPARE(table->model()->index(0,WeatherModel::City).data().toString(),QString("Ставрополь"));
        table->selectRow(0);table->setCurrentIndex(table->model()->index(0,WeatherModel::City));
        QTimer::singleShot(20,&window,[]{
            auto box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if(box)box->button(QMessageBox::Yes)->click();
        });
        QTest::mouseClick(remove,Qt::LeftButton);QCOMPARE(table->model()->rowCount(),0);
        QVERIFY(window.close());
    }

    void uiLaunch() {
        QTemporaryDir d;MainWindow window(d.path());QVERIFY(window.ready());
        QVERIFY(window.initializeDemo());window.show();QTest::qWait(100);
        auto table=window.findChild<QTableView*>("diaryTable");QVERIFY(table);QCOMPARE(table->model()->rowCount(),7);
        auto search=window.findChild<QLineEdit*>("search");QVERIFY(search);search->setText("Несуществующий");QCOMPARE(table->model()->rowCount(),0);
        search->clear();QCOMPARE(table->model()->rowCount(),7);window.resize(1000,700);QTest::qWait(100);QVERIFY(window.backupNow());
        QVERIFY(window.close());
    }
};
QTEST_MAIN(DiaryTests)
#include "test_diary.moc"
