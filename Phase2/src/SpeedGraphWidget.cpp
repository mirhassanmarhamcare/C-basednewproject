#include "SpeedGraphWidget.h"
#include "Theme.h"
#include <QPainter>
#include <QPainterPath>
#include <QFontMetrics>

SpeedGraphWidget::SpeedGraphWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(46);
}

void SpeedGraphWidget::pushSample(double bps) {
    samples_.push_back(bps);
    if (samples_.size() > MAX_SAMPLES)
        samples_.pop_front();

    // Update peak
    peakBps_ = 1.0;
    for (double s : samples_)
        peakBps_ = qMax(peakBps_, s);

    update();
}

void SpeedGraphWidget::setCurrentSpeed(double bps) { currentBps_ = bps; update(); }
void SpeedGraphWidget::setEta(int s)               { etaSeconds_ = s;   update(); }
void SpeedGraphWidget::setConnections(int n)        { connections_ = n;  update(); }

void SpeedGraphWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int kpiW   = 160;
    const int graphW = width() - kpiW;
    const int graphH = height() - 22; // fix padding
    const int barArea= graphH - 16; 

    // ── Graph label ──
    QFont labelFont; labelFont.setFamily("Segoe UI"); labelFont.setPointSize(9);
    labelFont.setWeight(QFont::Bold);
    p.setFont(labelFont);
    p.setPen(QColor(255,255,255,51));
    p.drawText(QRect(0, 0, graphW, 14), Qt::AlignLeft | Qt::AlignVCenter,
               "TRANSFER SPEED");

    // ── Bars ──
    if (!samples_.empty()) {
        int n = samples_.size();
        double barW = qMax(3.0, (double)(graphW - n) / MAX_SAMPLES);
        double spacing = barW + 1.0;

        for (int i = 0; i < n; i++) {
            double norm = samples_[i] / peakBps_;
            int bh = qMax(2, (int)(barArea * norm));
            double xPos = i * spacing;
            double alpha = 0.3 + norm * 0.7;

            QColor barColor(10, 132, 255, (int)(alpha * 255));
            p.setBrush(barColor);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(QRectF(xPos, 14 + barArea - bh, barW, bh), 2, 2);
        }
    }

    // ── KPI panel ──
    struct KPI { QString val; QString lbl; };
    QList<KPI> kpis;

    kpis.append({formatSpeed(currentBps_), "MB/S"});
    kpis.append({formatETA(etaSeconds_),   "ETA"});
    kpis.append({QString::number(connections_), "CONN"});

    int kpiX = graphW;
    int kpiColW = kpiW / 3;

    QFont valFont; valFont.setFamily("Segoe UI"); valFont.setPointSize(20);
    valFont.setWeight(QFont::Bold);
    QFont lblFont; lblFont.setFamily("Segoe UI"); lblFont.setPointSize(9);
    lblFont.setWeight(QFont::Bold);

    for (int i = 0; i < kpis.size(); i++) {
        int cx = kpiX + i * kpiColW;
        int cy = height() / 2;

        p.setFont(valFont);
        p.setPen(QColor("#f0f0f5"));
        p.drawText(QRect(cx, cy - 18, kpiColW, 26),
                   Qt::AlignRight | Qt::AlignVCenter, kpis[i].val);

        p.setFont(lblFont);
        p.setPen(QColor(255,255,255,51));
        p.drawText(QRect(cx, cy + 10, kpiColW, 14),
                   Qt::AlignRight | Qt::AlignVCenter, kpis[i].lbl.toUpper());
    }
}

QString SpeedGraphWidget::formatSpeed(double bps) const {
    if (bps <= 0) return "0";
    if (bps >= 1073741824) return QString::number(bps/1073741824,'f',1);
    if (bps >= 1048576)    return QString::number(bps/1048576,'f',1);
    if (bps >= 1024)       return QString::number(bps/1024,'f',0);
    return QString::number((int)bps);
}

QString SpeedGraphWidget::formatETA(int s) const {
    if (s <= 0) return "—";
    int h = s/3600, m = (s%3600)/60, sec = s%60;
    if (h > 0) return QString("%1h%2m").arg(h).arg(m);
    return QString("%1:%2").arg(m).arg(sec,2,10,QChar('0'));
}

QString SpeedGraphWidget::formatBytes(double b) const {
    if (b >= 1073741824) return QString::number(b/1073741824,'f',1)+" GB";
    if (b >= 1048576)    return QString::number(b/1048576,'f',1)+" MB";
    if (b >= 1024)       return QString::number(b/1024,'f',1)+" KB";
    return QString::number((int)b)+" B";
}
