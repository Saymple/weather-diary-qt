#pragma once
#include "core/weatherentry.h"
#include <QDialog>
#include <QDateEdit>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QComboBox>
#include <QPlainTextEdit>
#include <QLabel>

// Фильтр числовых полей пропускает служебные клавиши и знаки числа.
class NumericFilter : public QObject {
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject *watched,QEvent *event) override;
};

// Общая форма добавления и редактирования наблюдения.
class EntryDialog : public QDialog {
    Q_OBJECT
public:
    explicit EntryDialog(WeatherEntry entry,QWidget *parent=nullptr);
    WeatherEntry entry() const {return m_entry;}
protected:
    void accept() override;
    void showEvent(QShowEvent *event) override;
private:
    WeatherEntry m_entry;
    QDateEdit *m_date;
    QLineEdit *m_city;
    QDoubleSpinBox *m_temperature;
    QSpinBox *m_humidity;
    QDoubleSpinBox *m_wind;
    QComboBox *m_condition;
    QPlainTextEdit *m_note;
    QLabel *m_error;
};
