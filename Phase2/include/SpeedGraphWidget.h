#pragma once
#include <QWidget>
#include <deque>
#include <QTimer>

class SpeedGraphWidget : public QWidget {
    Q_OBJECT
public:
    explicit SpeedGraphWidget(QWidget* parent = nullptr);

    void pushSample(double bps);
    void setCurrentSpeed(double bps);
    void setEta(int seconds);
    void setConnections(int n);

protected:
    void paintEvent(QPaintEvent*) override;
    QSize sizeHint() const override { return {300, 66}; }
    QSize minimumSizeHint() const override { return {200, 66}; }

private:
    static constexpr int MAX_SAMPLES = 60; // 30 seconds at 2Hz

    std::deque<double> samples_;
    double  peakBps_       = 1.0;
    double  currentBps_    = 0.0;
    int     etaSeconds_    = -1;
    int     connections_   = 0;

    QString formatSpeed(double bps) const;
    QString formatETA(int s) const;
    QString formatBytes(double b) const;
};
