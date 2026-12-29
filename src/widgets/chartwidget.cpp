#include "chartwidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QToolTip>
#include <algorithm>
#include <cmath>

namespace {
constexpr int CHART_MARGIN=48;
constexpr int GRAPH_BOTTOM=38;
constexpr int GRID_LINES=4;
constexpr int MAX_POINTS=60;
constexpr int ANIMATION_MS=550;
const QColor LINE_COLOR("#38a7d8");
}
ChartWidget::ChartWidget(QWidget *parent):QWidget(parent),m_animation(new QPropertyAnimation(this,"progress",this)) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    m_animation->setDuration(ANIMATION_MS);m_animation->setEasingCurve(QEasingCurve::OutCubic);
}
QSize ChartWidget::minimumSizeHint() const {return {320,145};}
QRectF ChartWidget::plotRect() const {return QRectF(rect()).adjusted(CHART_MARGIN,16,-24,-GRAPH_BOTTOM);}
void ChartWidget::setProgress(qreal v) {m_progress=v;update();emit progressChanged();}
void ChartWidget::setEntries(QList<WeatherEntry> rows) {
    std::sort(rows.begin(),rows.end(),[](const auto &a,const auto &b){return a.date<b.date;});
    if(rows.size()>MAX_POINTS) rows=rows.mid(rows.size()-MAX_POINTS);
    m_entries=std::move(rows);m_hover=-1;m_points.clear();
    m_animation->stop();m_animation->setStartValue(0.0);m_animation->setEndValue(1.0);m_animation->start();
}
void ChartWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(),palette().base());
    const auto r=plotRect();
    if(m_entries.isEmpty()||r.width()<1||r.height()<1) {
        p.setPen(palette().text().color());p.drawText(rect(),Qt::AlignCenter,"Нет наблюдений для графика");return;
    }
    double lo=m_entries.first().temperature,hi=lo;
    for(const auto &e:m_entries){lo=std::min(lo,e.temperature);hi=std::max(hi,e.temperature);}
    lo=std::floor(lo-1);hi=std::ceil(hi+1);
    const auto range=hi-lo;
    const int grid=qBound(1,int(r.height()/22),GRID_LINES);
    for(int i=0;i<=grid;++i) {
        qreal y=r.bottom()-r.height()*i/grid;
        p.setPen(QPen(palette().midlight().color(),1));p.drawLine(QPointF(r.left(),y),QPointF(r.right(),y));
        p.setPen(palette().text().color());p.drawText(QRectF(0,y-9,CHART_MARGIN-5,18),Qt::AlignRight,
            QString::number(lo+range*i/grid,'f',1)+"°");
    }
    m_points.clear();QPolygonF path;
    for(qsizetype i=0;i<m_entries.size();++i) {
        qreal x=m_entries.size()==1?r.center().x():r.left()+r.width()*i/(m_entries.size()-1);
        qreal y=r.bottom()-r.height()*(m_entries[i].temperature-lo)/range;
        QPointF point(x,y);m_points.append(point);path<<point;
    }
    p.save();p.setClipRect(QRectF(r.left()-5,r.top()-8,r.width()*m_progress+10,r.height()+16));
    QPolygonF fill=path;fill<<QPointF(path.last().x(),r.bottom())<<QPointF(path.first().x(),r.bottom());
    QColor area=LINE_COLOR;area.setAlpha(35);p.setBrush(area);p.setPen(Qt::NoPen);p.drawPolygon(fill);
    p.setBrush(Qt::NoBrush);p.setPen(QPen(LINE_COLOR,3));p.drawPolyline(path);
    p.setBrush(LINE_COLOR);for(const auto &point:path)p.drawEllipse(point,3.8,3.8);
    if(m_hover>=0&&m_hover<m_points.size()) {
        const auto pt=m_points[m_hover];p.setPen(QPen(LINE_COLOR,1,Qt::DashLine));p.drawLine(QPointF(pt.x(),r.top()),QPointF(pt.x(),r.bottom()));
        p.setBrush(palette().base());p.setPen(QPen(LINE_COLOR,3));p.drawEllipse(pt,6,6);
    }
    p.restore();p.setPen(palette().text().color());
    p.drawText(QRectF(r.left(),r.bottom()+8,r.width()/2,24),Qt::AlignLeft,m_entries.first().date.toString("dd.MM.yyyy"));
    if(m_entries.size()>1)p.drawText(QRectF(r.center().x(),r.bottom()+8,r.width()/2,24),Qt::AlignRight,m_entries.last().date.toString("dd.MM.yyyy"));
}
void ChartWidget::mouseMoveEvent(QMouseEvent *e) {
    m_hover=-1;double distance=16;
    for(qsizetype i=0;i<m_points.size();++i) {
        const auto d=std::abs(m_points[i].x()-e->position().x());
        if(d<distance) {distance=d;m_hover=int(i);}
    }
    if(m_hover>=0) {
        const auto &v=m_entries[m_hover];
        QToolTip::showText(e->globalPosition().toPoint(),QString("%1 • %2\n%3 °C | %4").arg(v.date.toString("dd.MM"),v.city).arg(v.temperature).arg(v.condition),this);
    }
    update();
}
void ChartWidget::mousePressEvent(QMouseEvent *e) {mouseMoveEvent(e);}
void ChartWidget::leaveEvent(QEvent*) {m_hover=-1;update();}

LoadingSpinner::LoadingSpinner(QWidget *parent):QWidget(parent),m_animation(new QPropertyAnimation(this,"angle",this)) {
    setFixedSize(26,26);m_animation->setStartValue(0.0);m_animation->setEndValue(360.0);
    m_animation->setDuration(850);m_animation->setLoopCount(-1);hide();
}
void LoadingSpinner::setAngle(qreal value){m_angle=value;update();emit angleChanged();}
void LoadingSpinner::setBusy(bool busy){setVisible(busy);if(busy)m_animation->start();else m_animation->stop();}
void LoadingSpinner::paintEvent(QPaintEvent*) {
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(LINE_COLOR,3,Qt::SolidLine,Qt::RoundCap));
    p.drawArc(QRectF(rect()).adjusted(4,4,-4,-4),int(m_angle*16),240*16);
}
