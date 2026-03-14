#include "DownloadTableWidget.h"
#include "Theme.h"
#include <QVBoxLayout>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QFileInfo>
#include <QDateTime>
#include <sstream>
#include <iomanip>

// ─── DownloadDelegate ────────────────────────────────────────────────────────

DownloadDelegate::DownloadDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

QSize DownloadDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const {
    return {100, 48};
}

void DownloadDelegate::paint(QPainter* p, const QStyleOptionViewItem& opt,
                              const QModelIndex& idx) const {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);

    bool selected = opt.state & QStyle::State_Selected;
    bool hovered  = opt.state & QStyle::State_MouseOver;

    // Row background
    if (selected) {
        p->fillRect(opt.rect, QColor(10, 132, 255, 18));
    } else {
        DownloadStatus status = static_cast<DownloadStatus>(idx.data(ROLE_STATUS).toInt());
        if (status == DownloadStatus::Downloading || status == DownloadStatus::Connecting || status == DownloadStatus::Merging) {
            p->fillRect(opt.rect, QColor(255, 255, 255, 7));
        } else if (hovered) {
            p->fillRect(opt.rect, QColor(255, 255, 255, 6));
        }
    }

    int col = idx.column();
    QRect r = opt.rect;

    if (col == COL_ICON) {
        // File type icon
        QString ext = idx.data(ROLE_FILE_EXT).toString().toUpper();
        DownloadStatus status = static_cast<DownloadStatus>(idx.data(ROLE_STATUS).toInt());

        QColor iconBg, iconFg;
        switch (status) {
            case DownloadStatus::Downloading:
            case DownloadStatus::Connecting:
            case DownloadStatus::Merging:
                iconBg = QColor(10,132,255,38);  iconFg = QColor("#0A84FF"); break;
            case DownloadStatus::Completed:
                iconBg = QColor(50,215,75,26);   iconFg = QColor("#32d74b"); break;
            case DownloadStatus::Paused:
                iconBg = QColor(255,159,10,26);  iconFg = QColor("#ff9f0a"); break;
            case DownloadStatus::Failed:
                iconBg = QColor(255,69,58,26);   iconFg = QColor("#ff453a"); break;
            default:
                iconBg = QColor(255,255,255,13); iconFg = QColor(255,255,255,77); break;
        }

        QRect iconRect(r.left() + 8, r.top() + (r.height() - 30) / 2, 30, 30);
        p->setBrush(iconBg);
        p->setPen(Qt::NoPen);
        p->drawRoundedRect(iconRect, 8, 8);

        QFont f; f.setFamily("Segoe UI"); f.setPointSize(8); f.setWeight(QFont::Bold);
        p->setFont(f);
        p->setPen(iconFg);
        p->drawText(iconRect, Qt::AlignCenter,
                    ext.isEmpty() ? "?" : ext.left(4));

    } else if (col == COL_PROGRESS) {
        int pct = idx.data(ROLE_PERCENT).toInt();
        DownloadStatus status = static_cast<DownloadStatus>(idx.data(ROLE_STATUS).toInt());

        QColor barColor;
        switch(status) {
            case DownloadStatus::Downloading:
            case DownloadStatus::Connecting:
            case DownloadStatus::Merging:   barColor = QColor("#0A84FF"); break;
            case DownloadStatus::Completed: barColor = QColor("#32d74b"); break;
            case DownloadStatus::Paused:    barColor = QColor("#ff9f0a"); break;
            case DownloadStatus::Failed:    barColor = QColor("#ff453a"); break;
            default:                        barColor = QColor(255,255,255,40); break;
        }

        // Track
        QRect trackRect(r.left() + 2, r.top() + r.height()/2 - 8, r.width() - 4, 4);
        p->setBrush(QColor(255,255,255,18));
        p->setPen(Qt::NoPen);
        p->drawRoundedRect(trackRect, 2, 2);

        // Fill
        if (pct > 0) {
            int fillW = (trackRect.width() * pct) / 100;
            QRect fillRect = trackRect;
            fillRect.setWidth(fillW);
            p->setBrush(barColor);
            p->drawRoundedRect(fillRect, 2, 2);
        }

        // Percentage text (directly below)
        QFont f; f.setFamily("Segoe UI"); f.setPointSize(10);
        p->setFont(f);
        p->setPen(status == DownloadStatus::Completed
                  ? QColor("#32d74b") : QColor(255,255,255,102));
        p->drawText(QRect(r.left(), trackRect.bottom() + 4, r.width(), 14),
                    Qt::AlignLeft, pct > 0 ? QString::number(pct) + "%" : "—");

    } else if (col == COL_STATUS) {
        DownloadStatus status = static_cast<DownloadStatus>(idx.data(ROLE_STATUS).toInt());
        QString label;
        QColor fg, bg;
        switch (status) {
            case DownloadStatus::Downloading:
            case DownloadStatus::Connecting:
            case DownloadStatus::Merging:
                label="Active"; fg=QColor("#0A84FF"); bg=QColor(10,132,255,31); break;
            case DownloadStatus::Completed:
                label="Done";   fg=QColor("#32d74b"); bg=QColor(50,215,75,26);  break;
            case DownloadStatus::Paused:
                label="Paused"; fg=QColor("#ff9f0a"); bg=QColor(255,159,10,26); break;
            case DownloadStatus::Failed:
                label="Failed"; fg=QColor("#ff453a"); bg=QColor(255,69,58,26);  break;
            case DownloadStatus::Queued:
                label="Queue";  fg=QColor(255,255,255,102); bg=QColor(255,255,255,13); break;
            case DownloadStatus::Cancelled:
                label="Cancel"; fg=QColor(255,255,255,77);  bg=QColor(255,255,255,10); break;
            default:
                label="—"; fg=QColor(255,255,255,77); bg=Qt::transparent; break;
        }

        QFont f; f.setFamily("Segoe UI"); f.setPointSize(10); f.setWeight(QFont::Medium);
        QFontMetrics fm(f);
        int tw = fm.horizontalAdvance(label) + 16;
        int bx = r.left() + 2;
        int by = r.top() + (r.height() - 22) / 2;
        QRect chipRect(bx, by, tw, 22);

        p->setBrush(bg);
        p->setPen(Qt::NoPen);
        p->drawRoundedRect(chipRect, 6, 6);

        p->setFont(f);
        p->setPen(fg);
        p->drawText(chipRect, Qt::AlignCenter, label);

    } else {
        // Plain text columns
        QString text = idx.data(Qt::DisplayRole).toString();
        QColor textColor;

        if (col == COL_SPEED) {
            bool isActive = text.contains("/s") && text != "—";
            textColor = isActive ? QColor("#32d74b") : QColor(255,255,255,51);
        } else if (col == COL_FILENAME) {
            textColor = QColor("#f0f0f5");
        } else {
            textColor = QColor(255,255,255,122);
        }

        QFont f; f.setFamily("Segoe UI");
        if (col == COL_FILENAME) {
            f.setPointSize(12);
        } else {
            f.setPointSize(11);
        }
        if (col == COL_SPEED && textColor == QColor("#32d74b")) {
            f.setWeight(QFont::Medium);
        }
        p->setFont(f);
        p->setPen(textColor);

        int pad = (col == COL_FILENAME) ? 2 : 2;
        p->drawText(r.adjusted(pad, 0, -pad, 0),
                    Qt::AlignVCenter | (col == COL_FILENAME ? Qt::AlignLeft : Qt::AlignLeft),
                    text);
    }

    p->restore();
}

// ─── DownloadTableWidget ──────────────────────────────────────────────────────

DownloadTableWidget::DownloadTableWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    setupTable();
    layout->addWidget(table_);
}

void DownloadTableWidget::setupTable() {
    table_ = new QTableWidget(0, COL_COUNT, this);
    table_->setItemDelegate(new DownloadDelegate(table_));

    // Headers
    QStringList headers{"", "Filename", "Progress", "Size", "Speed", "ETA", "Status"};
    table_->setHorizontalHeaderLabels(headers);

    auto* hdr = table_->horizontalHeader();
    hdr->setSectionResizeMode(COL_ICON,     QHeaderView::Fixed);
    hdr->setSectionResizeMode(COL_FILENAME, QHeaderView::Stretch);
    hdr->setSectionResizeMode(COL_PROGRESS, QHeaderView::Fixed);
    hdr->setSectionResizeMode(COL_SIZE,     QHeaderView::Fixed);
    hdr->setSectionResizeMode(COL_SPEED,    QHeaderView::Fixed);
    hdr->setSectionResizeMode(COL_ETA,      QHeaderView::Fixed);
    hdr->setSectionResizeMode(COL_STATUS,   QHeaderView::Fixed);

    table_->setColumnWidth(COL_ICON,     46);
    table_->setColumnWidth(COL_PROGRESS, 110);
    table_->setColumnWidth(COL_SIZE,     100);
    table_->setColumnWidth(COL_SPEED,    90);
    table_->setColumnWidth(COL_ETA,      66);
    table_->setColumnWidth(COL_STATUS,   88);

    table_->verticalHeader()->hide();
    table_->setShowGrid(false);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setMouseTracking(true);
    table_->setAlternatingRowColors(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setFocusPolicy(Qt::NoFocus);

    for (int i = 0; i < COL_COUNT; i++) {
        auto* item = new QTableWidgetItem(headers[i]);
        item->setForeground(QColor(255,255,255,51));
        table_->setHorizontalHeaderItem(i, item);
    }

    table_->setStyleSheet(R"(
        QTableWidget {
            background: #08080b;
            border: none;
            gridline-color: transparent;
        }
        QTableWidget::item {
            padding: 0px;
            border: none;
            border-bottom: 1px solid rgba(255,255,255,0.03);
        }
        QTableWidget::item:selected {
            background: rgba(10,132,255,0.07);
        }
        QHeaderView::section {
            background: #0e0e12;
            color: rgba(255,255,255,0.2);
            font-size: 10px;
            font-weight: 700;
            letter-spacing: 2px;
            padding: 5px 8px;
            border: none;
            border-bottom: 1px solid rgba(255,255,255,0.06);
            text-transform: uppercase;
        }
    )");

    table_->verticalHeader()->setDefaultSectionSize(52);
    table_->setRowHeight(0, 52);
}

void DownloadTableWidget::upsertRow(const DownloadProgress& p,
                                    const QString& url,
                                    const QString& filename) {
    int row = findRow(QString::fromStdString(p.id));
    if (row < 0) {
        row = table_->rowCount();
        table_->insertRow(row);
        table_->setRowHeight(row, 52);

        // Create items for all columns
        for (int c = 0; c < COL_COUNT; c++)
            table_->setItem(row, c, new QTableWidgetItem());
    }

    QString ext = QFileInfo(filename).suffix().toUpper();

    // Set data on all items
    for (int c = 0; c < COL_COUNT; c++) {
        auto* item = table_->item(row, c);
        if (!item) { item = new QTableWidgetItem(); table_->setItem(row, c, item); }
        item->setData(ROLE_ID,        QString::fromStdString(p.id));
        item->setData(ROLE_STATUS,    static_cast<int>(p.status));
        item->setData(ROLE_PERCENT,   p.percent);
        item->setData(ROLE_SPEED_BPS, p.speedBps);
        item->setData(ROLE_FILE_EXT,  ext);
    }

    // Filename column: display text + sub-url
    table_->item(row, COL_FILENAME)->setText(filename);
    table_->item(row, COL_FILENAME)->setData(Qt::ToolTipRole, url);

    // Size
    if (p.totalBytes > 0)
        table_->item(row, COL_SIZE)->setText(
            formatBytes(p.downloadedBytes) + " / " + formatBytes(p.totalBytes));
    else
        table_->item(row, COL_SIZE)->setText("—");

    // Speed
    if (p.speedBps > 0)
        table_->item(row, COL_SPEED)->setText(formatSpeed(p.speedBps));
    else
        table_->item(row, COL_SPEED)->setText("—");

    // ETA
    table_->item(row, COL_ETA)->setText(
        p.etaSeconds > 0 ? formatETA(p.etaSeconds) : "—");

    applyFilter();
}

void DownloadTableWidget::removeRow(const QString& id) {
    int row = findRow(id);
    if (row >= 0) table_->removeRow(row);
}

void DownloadTableWidget::setFilter(const QString& filter, const QString& search) {
    currentFilter_ = filter;
    searchText_    = search;
    applyFilter();
}

void DownloadTableWidget::applyFilter() {
    for (int row = 0; row < table_->rowCount(); row++) {
        auto* item = table_->item(row, COL_STATUS);
        if (!item) continue;

        auto status = static_cast<DownloadStatus>(item->data(ROLE_STATUS).toInt());
        QString fname = table_->item(row, COL_FILENAME)
                        ? table_->item(row, COL_FILENAME)->text() : "";

        bool statusMatch = true;
        if (currentFilter_ == "active") {
            statusMatch = (status == DownloadStatus::Downloading ||
                           status == DownloadStatus::Connecting  ||
                           status == DownloadStatus::Merging);
        } else if (currentFilter_ == "paused") {
            statusMatch = (status == DownloadStatus::Paused);
        } else if (currentFilter_ == "done") {
            statusMatch = (status == DownloadStatus::Completed);
        } else if (currentFilter_ == "failed") {
            statusMatch = (status == DownloadStatus::Failed);
        }

        bool searchMatch = searchText_.isEmpty() ||
                           fname.contains(searchText_, Qt::CaseInsensitive);

        table_->setRowHidden(row, !statusMatch || !searchMatch);
    }
}

QString DownloadTableWidget::selectedId() const {
    auto sel = table_->selectedItems();
    if (sel.isEmpty()) return {};
    return sel.first()->data(ROLE_ID).toString();
}

int DownloadTableWidget::findRow(const QString& id) const {
    for (int row = 0; row < table_->rowCount(); row++) {
        auto* item = table_->item(row, COL_ICON);
        if (item && item->data(ROLE_ID).toString() == id)
            return row;
    }
    return -1;
}

QString DownloadTableWidget::formatBytes(size_t bytes) const {
    if (bytes >= 1073741824ULL)
        return QString::number(bytes/1073741824.0,'f',1) + " GB";
    if (bytes >= 1048576)
        return QString::number(bytes/1048576.0,'f',1) + " MB";
    if (bytes >= 1024)
        return QString::number(bytes/1024.0,'f',1) + " KB";
    return QString::number(bytes) + " B";
}

QString DownloadTableWidget::formatSpeed(double bps) const {
    return formatBytes(static_cast<size_t>(bps)) + "/s";
}

QString DownloadTableWidget::formatETA(int secs) const {
    if (secs < 0)  return "--:--";
    int h = secs/3600, m = (secs%3600)/60, s = secs%60;
    if (h > 0) return QString("%1h %2m").arg(h).arg(m);
    return QString("%1:%2").arg(m).arg(s,2,10,QChar('0'));
}
