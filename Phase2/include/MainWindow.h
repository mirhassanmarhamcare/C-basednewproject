#pragma once
#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QTimer>
#include "DownloadManager.h"

class QStackedWidget;
class QLineEdit;
class QListWidget;
class QLabel;
class SidebarWidget;
class DownloadTableWidget;
class SpeedGraphWidget;
class AddUrlDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private slots:
    void onAddUrl();
    void onPause();
    void onResume();
    void onRemove();
    void onPauseAll();
    void onResumeAll();
    void onOpenFolder();
    void onSearch(const QString& text);
    void onSidebarFilterChanged(const QString& filter);
    void onProgressUpdate(const DownloadProgress& progress);
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onRefreshTimer();

private:
    void setupUi();
    void setupTray();
    void setupConnections();
    void applyTheme();

    // Core engine
    DownloadManager* manager_;

    // UI panels
    SidebarWidget*       sidebar_;
    DownloadTableWidget* table_;
    SpeedGraphWidget*    speedGraph_;

    // Tray
    QSystemTrayIcon* trayIcon_;
    QMenu*           trayMenu_;

    // Refresh timer
    QTimer* refreshTimer_;

    // Window dragging (frameless)
    bool    dragging_   = false;
    QPoint  dragOffset_;

    QString currentFilter_ = "all";
    QString searchText_;
};
