#pragma once
#include <QWidget>
#include <QTableWidget>
#include <QStyledItemDelegate>
#include <QPainter>
#include "DownloadManager.h"

// ─── Custom delegate: renders progress bar + status chip inline ───────────────

class DownloadDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit DownloadDelegate(QObject* parent = nullptr);
    void paint(QPainter* p, const QStyleOptionViewItem& opt,
               const QModelIndex& idx) const override;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override;
};

// ─── Column indices ───────────────────────────────────────────────────────────

enum Col {
    COL_ICON     = 0,
    COL_FILENAME = 1,
    COL_PROGRESS = 2,
    COL_SIZE     = 3,
    COL_SPEED    = 4,
    COL_ETA      = 5,
    COL_STATUS   = 6,
    COL_COUNT    = 7
};

// Custom data roles
enum DataRole {
    ROLE_ID         = Qt::UserRole + 1,
    ROLE_STATUS     = Qt::UserRole + 2,
    ROLE_PERCENT    = Qt::UserRole + 3,
    ROLE_SPEED_BPS  = Qt::UserRole + 4,
    ROLE_FILE_EXT   = Qt::UserRole + 5,
};

// ─── DownloadTableWidget ──────────────────────────────────────────────────────

class DownloadTableWidget : public QWidget {
    Q_OBJECT
public:
    explicit DownloadTableWidget(QWidget* parent = nullptr);

    // Called by MainWindow to push progress updates
    void upsertRow(const DownloadProgress& p, const QString& url,
                   const QString& filename);
    void removeRow(const QString& id);
    void setFilter(const QString& filter, const QString& search = "");
    void applyFilter();

    QString selectedId() const;

signals:
    void selectionChanged(const QString& id);
    void doubleClicked(const QString& id);

private:
    QTableWidget* table_;
    QString       currentFilter_;
    QString       searchText_;

    void setupTable();
    int  findRow(const QString& id) const;
    void styleRow(int row, DownloadStatus status);
    QColor statusColor(DownloadStatus s) const;
    QString statusLabel(DownloadStatus s) const;
    QString formatBytes(size_t bytes) const;
    QString formatSpeed(double bps) const;
    QString formatETA(int secs) const;
};
