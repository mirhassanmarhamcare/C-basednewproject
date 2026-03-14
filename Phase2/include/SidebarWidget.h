#pragma once
#include <QWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <functional>

class SidebarItem : public QWidget {
    Q_OBJECT
public:
    SidebarItem(const QString& id, const QString& label,
                const QColor& iconColor, const QString& iconSvgPath,
                QWidget* parent = nullptr);

    void setActive(bool active);
    void setCount(int count);
    QString id() const { return id_; }

signals:
    void clicked(const QString& id);

protected:
    void mousePressEvent(QMouseEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;
    void paintEvent(QPaintEvent*) override;

private:
    QString  id_;
    QString  label_;
    QColor   iconColor_;
    bool     active_  = false;
    bool     hovered_ = false;
    int      count_   = -1;
};

class SidebarWidget : public QWidget {
    Q_OBJECT
public:
    explicit SidebarWidget(QWidget* parent = nullptr);
    void setFilter(const QString& id);
    void updateCounts(int active, int paused, int done, int failed, int total);

signals:
    void filterChanged(const QString& id);

private:
    void addSection(const QString& label);
    void addItem(const QString& id, const QString& label,
                 const QColor& color);

    QVBoxLayout* layout_;
    QList<SidebarItem*> items_;
};
