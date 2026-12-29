#include "entrydialog.h"
#include <QFormLayout>
#include <QVBoxLayout>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QRegularExpressionValidator>
#include <QPropertyAnimation>
#include <QGuiApplication>
#include <QUuid>

bool NumericFilter::eventFilter(QObject *watched,QEvent *event) {
    if(event->type()==QEvent::KeyPress) {
        auto key=static_cast<QKeyEvent*>(event);
        if(!(key->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier))) {
            for(const auto ch:key->text()) {
                if(ch.isPrint()&&!ch.isDigit()&&ch!='-'&&ch!='+'&&ch!='.'&&ch!=',') return true;
            }
        }
    }
    return QObject::eventFilter(watched,event);
}
EntryDialog::EntryDialog(WeatherEntry e,QWidget *parent):QDialog(parent),m_entry(std::move(e)) {
    const bool isNew=m_entry.id.isEmpty();
    if(isNew)m_entry.id=QUuid::createUuid().toString(QUuid::WithoutBraces);
    setWindowTitle(isNew?"Новое наблюдение":"Изменить наблюдение");
    setMinimumWidth(420);
    auto layout=new QVBoxLayout(this);
    auto form=new QFormLayout;layout->addLayout(form);
    m_date=new QDateEdit(m_entry.date.isValid()?m_entry.date:QDate::currentDate(),this);
    m_date->setCalendarPopup(true);m_date->setMaximumDate(QDate::currentDate());m_date->setDisplayFormat("dd.MM.yyyy");
    m_city=new QLineEdit(m_entry.city,this);m_city->setPlaceholderText("Например, Ставрополь");
    m_city->setMaxLength(Limits::MAX_CITY);m_city->setObjectName("entryCity");
    m_city->setValidator(new QRegularExpressionValidator(QRegularExpression(R"([\p{L}\p{M}\d\s.,'’()-]{1,100})"),m_city));
    m_temperature=new QDoubleSpinBox(this);m_temperature->setRange(Limits::MIN_TEMP,Limits::MAX_TEMP);
    m_temperature->setDecimals(1);m_temperature->setValue(m_entry.temperature);m_temperature->setSuffix(" °C");
    m_humidity=new QSpinBox(this);m_humidity->setRange(0,Limits::MAX_HUMIDITY);m_humidity->setSuffix(" %");m_humidity->setValue(m_entry.humidity);
    m_wind=new QDoubleSpinBox(this);m_wind->setRange(0,Limits::MAX_WIND);m_wind->setDecimals(1);m_wind->setSuffix(" км/ч");m_wind->setValue(m_entry.wind);
    auto filter=new NumericFilter(this);
    for(auto spin:QList<QAbstractSpinBox*>{m_temperature,m_humidity,m_wind})
        for(auto edit:spin->findChildren<QLineEdit*>()) edit->installEventFilter(filter);
    m_condition=new QComboBox(this);m_condition->addItems(conditions());m_condition->setCurrentText(m_entry.condition);
    m_note=new QPlainTextEdit(m_entry.note,this);m_note->setPlaceholderText("Что заметили сегодня?");m_note->setMaximumHeight(110);
    form->addRow("Дата",m_date);form->addRow("Город *",m_city);form->addRow("Температура",m_temperature);
    form->addRow("Влажность",m_humidity);form->addRow("Ветер",m_wind);form->addRow("Погода",m_condition);
    form->addRow("Заметка",m_note);form->addRow("Источник",new QLabel(m_entry.source,this));
    m_error=new QLabel(this);m_error->setWordWrap(true);m_error->setStyleSheet("color:#c24135;");layout->addWidget(m_error);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,this);
    layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::accepted,this,&EntryDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,this,&EntryDialog::reject);
}
void EntryDialog::accept() {
    m_entry.date=m_date->date();m_entry.city=m_city->text().trimmed();
    m_entry.temperature=m_temperature->value();m_entry.humidity=m_humidity->value();m_entry.wind=m_wind->value();
    m_entry.condition=m_condition->currentText();m_entry.note=m_note->toPlainText();
    const auto error=EntryValidator::validate(m_entry);
    if(!error.isEmpty()||!m_city->hasAcceptableInput()) {m_error->setText(error.isEmpty()?"Проверьте название города.":error);return;}
    QDialog::accept();
}
void EntryDialog::showEvent(QShowEvent *e) {
    QDialog::showEvent(e);
#ifdef Q_OS_WIN
    auto fade=new QPropertyAnimation(this,"windowOpacity",this);fade->setDuration(220);
    fade->setStartValue(0.10);fade->setEndValue(1.0);fade->start(QAbstractAnimation::DeleteWhenStopped);
#endif
}
