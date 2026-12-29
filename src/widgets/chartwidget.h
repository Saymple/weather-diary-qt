#pragma once
#include "core/weatherentry.h"
#include <QWidget>
#include <QPropertyAnimation>

// График температуры по выбранным наблюдениям с интерактивной точкой.
class ChartWidget : public QWidget {
    Q_OBJECT
    Q_PROPERTY(qreal progress READ progress WRITE setProgress NOTIFY progressChanged)
public:
    explicit ChartWidget(QWidget *parent=nullptr);
    void setEntries(QList<WeatherEntry> entries);
    qreal progress() const {return m_progress;}
    void setProgress(qreal value);
    QSize minimumSizeHint() const override;
signals:
    void progressChanged();
protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *) override;
private:
    QRectF plotRect() const;
    QList<WeatherEntry> m_entries;
    QList<QPointF> m_points;
    qreal m_progress=1.0;
    int m_hover=-1;
    QPropertyAnimation *m_animation;
};

// Круговой индикатор асинхронных операций.
class LoadingSpinner : public QWidget {
    Q_OBJECT
    Q_PROPERTY(qreal angle READ angle WRITE setAngle NOTIFY angleChanged)
public:
    explicit LoadingSpinner(QWidget *parent=nullptr);
    qreal angle() const {return m_angle;}
    void setAngle(qreal value);
    void setBusy(bool busy);
signals:
    void angleChanged();
protected:
    void paintEvent(QPaintEvent*) override;
private:
    qreal m_angle=0;
    QPropertyAnimation *m_animation;
};
