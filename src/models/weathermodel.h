#pragma once
#include <QSqlTableModel>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include "core/weatherentry.h"

// Табличная модель читает SQLite. Заметку можно изменить прямо в строке.
class WeatherModel : public QSqlTableModel {
    Q_OBJECT
public:
    enum Column{Id,Date,City,Temperature,Humidity,Wind,Condition,Note,Source,ColumnCount};
    explicit WeatherModel(QSqlDatabase db,QObject *parent=nullptr);
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool setData(const QModelIndex &index,const QVariant &value,int role=Qt::EditRole) override;
    WeatherEntry entry(int row) const;
signals:
    void diaryChanged();
    void validationError(const QString &error);
};

// Фильтр ищет по городу, заметке и описанию; сохраняет числовую сортировку.
class WeatherFilter : public QSortFilterProxyModel {
    Q_OBJECT
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setSearch(const QString &search);
    void setCondition(const QString &condition);
protected:
    bool filterAcceptsRow(int row,const QModelIndex &parent) const override;
private:
    QString m_search;
    QString m_condition;
};

// Цвет температуры и стандартный редактор заметки.
class WeatherDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p,const QStyleOptionViewItem &option,const QModelIndex &index) const override;
};
