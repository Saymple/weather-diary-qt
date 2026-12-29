#include "weathermodel.h"
#include <QPainter>
#include <QSqlRecord>
#include <QSqlError>

WeatherModel::WeatherModel(QSqlDatabase db,QObject *parent):QSqlTableModel(parent,db) {
    setTable("entries"); setEditStrategy(OnFieldChange);
    const QStringList labels{"ID","Дата","Город","Температура, °C","Влажность, %","Ветер, км/ч","Погода","Заметка","Источник"};
    for(int i=0;i<labels.size();++i) setHeaderData(i,Qt::Horizontal,labels[i]);
    setSort(Date,Qt::DescendingOrder);
    select();
    while(canFetchMore()) fetchMore();
}
Qt::ItemFlags WeatherModel::flags(const QModelIndex &i) const {
    auto f=QSqlTableModel::flags(i);
    if(i.column()!=Note) f &= ~Qt::ItemIsEditable;
    return f;
}
bool WeatherModel::setData(const QModelIndex &i,const QVariant &v,int role) {
    if(role!=Qt::EditRole) return QSqlTableModel::setData(i,v,role);
    if(!i.isValid() || i.column()!=Note) return false;
    if(v.toString().size()>Limits::MAX_NOTE) { emit validationError("Заметка слишком длинная."); return false; }
    if(!QSqlTableModel::setData(i,v,role)) { emit validationError(lastError().text()); return false; }
    emit diaryChanged(); return true;
}

WeatherEntry WeatherModel::entry(int row) const {
    if(row<0 || row>=rowCount()) return {};
    auto r=record(row);
    return {r.value(Id).toString(),QDate::fromString(r.value(Date).toString(),Qt::ISODate),r.value(City).toString(),
        r.value(Temperature).toDouble(),r.value(Humidity).toInt(),r.value(Wind).toDouble(),
        r.value(Condition).toString(),r.value(Note).toString(),r.value(Source).toString()};
}

void WeatherFilter::setSearch(const QString &s) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_search=s.trimmed();
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_search=s.trimmed();
    invalidateFilter();
#endif
}
void WeatherFilter::setCondition(const QString &s) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_condition=s;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_condition=s;
    invalidateFilter();
#endif
}
bool WeatherFilter::filterAcceptsRow(int row,const QModelIndex &parent) const {
    auto m=sourceModel();
    if(!m) return false;
    if(!m_condition.isEmpty() && m->index(row,WeatherModel::Condition,parent).data().toString()!=m_condition) return false;
    if(m_search.isEmpty()) return true;
    for(int c:{WeatherModel::City,WeatherModel::Date,WeatherModel::Condition,WeatherModel::Note}) {
        if(m->index(row,c,parent).data().toString().contains(m_search,Qt::CaseInsensitive)) return true;
    }
    return false;
}
void WeatherDelegate::paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const {
    QStyleOptionViewItem custom(opt);
    initStyleOption(&custom,index);
    p->save();
    if(index.column()==WeatherModel::Temperature && !(opt.state & QStyle::State_Selected))
        custom.palette.setColor(QPalette::Text,index.data().toDouble()<0?QColor("#2563eb"):QColor("#c25a20"));
    QStyledItemDelegate::paint(p,custom,index);
    p->restore();
}
