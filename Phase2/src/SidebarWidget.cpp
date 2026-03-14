#include "SidebarWidget.h"
#include "Theme.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>

// ─── SidebarItem ──────────────────────────────────────────────────────────────

SidebarItem::SidebarItem(const QString& id, const QString& label,
                         const QColor& iconColor, const QString& /*iconSvg*/,
                         QWidget* parent)
    : QWidget(parent), id_(id), label_(label), iconColor_(iconColor)
{
    setFixedHeight(34);
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
}

void SidebarItem::setActive(bool active) {
    active_ = active;
    update();
}

void SidebarItem::setCount(int count) {
    count_ = count;
    update();
}

void SidebarItem::mousePressEvent(QMouseEvent*) {
    emit clicked(id_);
}

void SidebarItem::enterEvent(QEnterEvent*) {
    hovered_ = true;
    update();
}

void SidebarItem::leaveEvent(QEvent*) {
    hovered_ = false;
    update();
}

void SidebarItem::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int margin = 6;
    QRectF bg(margin, 1, width() - margin*2, height() - 2);

    // Background (entire item)
    if (active_) {
        p.setBrush(QColor(10, 132, 255, 33));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(bg, 7, 7);
    } else if (hovered_) {
        p.setBrush(QColor(255, 255, 255, 14));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(bg, 7, 7);
    }

    // Icon Tile (26x26 rounded rect)
    QRectF tileRect(margin + 4, (height() - 26) / 2.0, 26, 26);
    QColor tileBg = iconColor_;
    tileBg.setAlpha(active_ ? 38 : 26);
    p.setBrush(tileBg);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(tileRect, 7, 7);

    // Draw Vector Icon Shape
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    
    QPen iconPen(active_ ? iconColor_ : QColor(255,255,255,160), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(iconPen);
    p.setBrush(Qt::NoBrush);

    double cx = tileRect.center().x();
    double cy = tileRect.center().y();
    
    if (id_ == "all") {
        // 2x2 grid of 5x5px rounded rects
        p.setBrush(iconPen.color());
        p.setPen(Qt::NoPen);
        double startX = cx - 5.5; // (5*2 + 3)/2 = 6.5, so cx-6.5
        double startY = cy - 5.5; 
        for(int i=0; i<2; ++i) {
            for(int j=0; j<2; ++j) {
                p.drawRoundedRect(startX + i*8, startY + j*8, 5, 5, 1.5, 1.5);
            }
        }
    } else if (id_ == "documents") {
        // Document shape
        QRectF doc(cx - 6, cy - 8, 12, 16);
        QPainterPath path;
        path.moveTo(doc.left(), doc.top());
        path.lineTo(doc.right() - 4, doc.top());
        path.lineTo(doc.right(), doc.top() + 4);
        path.lineTo(doc.right(), doc.bottom());
        path.lineTo(doc.left(), doc.bottom());
        path.closeSubpath();
        p.drawPath(path);
        // Dog-ear
        p.drawLine(doc.right() - 4, doc.top(), doc.right() - 4, doc.top() + 4);
        p.drawLine(doc.right() - 4, doc.top() + 4, doc.right(), doc.top() + 4);
        // Lines
        p.drawLine(doc.left() + 3, cy, doc.right() - 3, cy);
        p.drawLine(doc.left() + 3, cy + 3, doc.right() - 3, cy + 3);
    } else if (id_ == "videos") {
        // Video play button
        p.drawRoundedRect(cx - 8, cy - 6, 16, 12, 2, 2);
        QPolygonF tri;
        tri << QPointF(cx - 2, cy - 3) << QPointF(cx - 2, cy + 3) << QPointF(cx + 3, cy);
        p.setBrush(iconPen.color());
        p.setPen(Qt::NoPen);
        p.drawPolygon(tri);
    } else if (id_ == "programs") {
        // Program window
        p.drawRect(cx - 8, cy - 6, 16, 12);
        p.drawLine(cx - 8, cy - 2, cx + 8, cy - 2);
        p.drawLine(cx - 5, cy + 2, cx - 1, cy + 2);
        p.drawLine(cx + 1, cy + 2, cx + 5, cy + 2);
    } else if (id_ == "other") {
        // Hamburger
        p.drawLine(cx - 7, cy - 4, cx + 7, cy - 4);
        p.drawLine(cx - 7, cy,     cx + 7, cy);
        p.drawLine(cx - 7, cy + 4, cx + 7, cy + 4);
    } else if (id_ == "active") {
        // Downward arrow
        p.drawLine(cx, cy - 8, cx, cy + 6);
        p.drawLine(cx - 4, cy + 2, cx, cy + 6);
        p.drawLine(cx + 4, cy + 2, cx, cy + 6);
        p.drawLine(cx - 6, cy + 8, cx + 6, cy + 8);
    } else if (id_ == "paused") {
        // Pause bars
        p.setBrush(iconPen.color());
        p.setPen(Qt::NoPen);
        p.drawRect(cx - 4, cy - 6, 3, 12);
        p.drawRect(cx + 1, cy - 6, 3, 12);
    } else if (id_ == "done") {
        // Checkmark circle
        p.drawEllipse(QPointF(cx, cy), 8, 8);
        QPolygonF check;
        check << QPointF(cx - 4, cy) << QPointF(cx - 1, cy + 3) << QPointF(cx + 4, cy - 2);
        p.drawPolyline(check);
    } else if (id_ == "failed") {
        // X circle
        p.drawEllipse(QPointF(cx, cy), 8, 8);
        p.drawLine(cx - 3, cy - 3, cx + 3, cy + 3);
        p.drawLine(cx + 3, cy - 3, cx - 3, cy + 3);
    } else {
        // Fallback grid
        p.setBrush(iconPen.color());
        p.setPen(Qt::NoPen);
        for(int x=-1; x<=1; x++) for(int y=-1; y<=1; y++)
            p.drawRect(cx + x*4 - 1, cy + y*4 - 1, 2, 2);
    }

    // Label (9px right of icon tile)
    QColor textColor = active_
        ? iconColor_
        : (hovered_ ? QColor("#f0f0f5") : QColor(255,255,255,122));
    p.setPen(textColor);
    QFont f; f.setFamily("Segoe UI"); f.setPointSize(12);
    if (active_) f.setWeight(QFont::Medium);
    p.setFont(f);

    int labelX = tileRect.right() + 9;
    p.drawText(QRectF(labelX, 0, width() - labelX - 40, height()),
               Qt::AlignVCenter, label_);

    // Count badge
    if (count_ >= 0) {
        QString ct = QString::number(count_);
        QFont bf; bf.setFamily("Segoe UI"); bf.setPointSize(10); bf.setWeight(QFont::Medium);
        p.setFont(bf);
        QFontMetrics fm(bf);
        int tw = fm.horizontalAdvance(ct) + 12;
        int bx = width() - margin - 4 - tw;
        int by = (height() - 16) / 2;
        QRectF badgeRect(bx, by, tw, 16);
        QColor badgeBg = active_
            ? QColor(10,132,255, 51)
            : QColor(255,255,255,23);
        p.setBrush(badgeBg);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(badgeRect, 8, 8);
        p.setPen(active_ ? iconColor_ : QColor(255,255,255,102));
        p.drawText(badgeRect, Qt::AlignCenter, ct);
    }
}

// ─── SidebarWidget ────────────────────────────────────────────────────────────

SidebarWidget::SidebarWidget(QWidget* parent) : QWidget(parent) {
    setFixedWidth(162);
    setStyleSheet("background: #08080b;");

    layout_ = new QVBoxLayout(this);
    layout_->setContentsMargins(0, 8, 0, 0);
    layout_->setSpacing(0);

    // Category section (top)
    addSection("Category");
    addItem("all",       "All files",  Theme::blue());
    addItem("documents", "Documents",  Theme::purple());
    addItem("videos",    "Videos",     Theme::amber());
    addItem("programs",  "Programs",   Theme::blue());
    addItem("other",     "Other",      QColor(255,255,255,80));

    // Queue section (below)
    addSection("Queue");
    addItem("active",    "Active",     Theme::blue());
    addItem("paused",    "Paused",     Theme::amber());
    addItem("done",      "Done",       Theme::green());
    addItem("failed",    "Failed",     Theme::red());

    layout_->addStretch();

    // Storage footer
    auto* foot = new QWidget;
    foot->setFixedHeight(56);
    foot->setStyleSheet("border-top: 1px solid rgba(255,255,255,0.06);");
    auto* fl = new QVBoxLayout(foot);
    fl->setContentsMargins(14, 8, 14, 8);
    fl->setSpacing(4);

    auto* diskLbl = new QLabel("38% of 380 GB used");
    diskLbl->setStyleSheet("color:rgba(255,255,255,0.2);font-size:10px;");

    auto* barBg = new QWidget; barBg->setFixedHeight(3);
    barBg->setStyleSheet("background:rgba(255,255,255,0.08);border-radius:1px;");
    auto* barFill = new QWidget(barBg); barFill->setFixedHeight(3);
    barFill->setFixedWidth(barBg->width() * 0.38);
    barFill->setStyleSheet("background:#0A84FF;border-radius:1px;");

    auto* freeLbl = new QLabel("142 GB free");
    freeLbl->setStyleSheet("color:rgba(255,255,255,0.2);font-size:10px;");

    fl->addWidget(diskLbl);
    fl->addWidget(barBg);
    fl->addWidget(freeLbl);
    layout_->addWidget(foot);

    // Activate "all" by default
    setFilter("all");
}

void SidebarWidget::addSection(const QString& label) {
    auto* lbl = new QLabel(label.toUpper());
    lbl->setStyleSheet(R"(
        color: rgba(255,255,255,0.2);
        font-size: 10px;
        font-weight: 700;
        letter-spacing: 2px;
        padding: 8px 14px 3px;
    )");
    layout_->addWidget(lbl);
}

void SidebarWidget::addItem(const QString& id, const QString& label, const QColor& color) {
    auto* item = new SidebarItem(id, label, color, "", this);
    connect(item, &SidebarItem::clicked, this, [this](const QString& filterId) {
        setFilter(filterId);
        emit filterChanged(filterId);
    });
    layout_->addWidget(item);
    items_.append(item);
}

void SidebarWidget::setFilter(const QString& id) {
    for (auto* item : items_)
        item->setActive(item->id() == id);
}

void SidebarWidget::updateCounts(int active, int paused, int done, int failed, int total) {
    for (auto* item : items_) {
        if      (item->id() == "all")    item->setCount(total);
        else if (item->id() == "active") item->setCount(active);
        else if (item->id() == "paused") item->setCount(paused);
        else if (item->id() == "done")   item->setCount(done);
        else if (item->id() == "failed") item->setCount(failed);
    }
}
