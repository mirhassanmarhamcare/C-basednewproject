#include "MainWindow.h"
#include "Theme.h"
#include "SidebarWidget.h"
#include "DownloadTableWidget.h"
#include "SpeedGraphWidget.h"
#include "AddUrlDialog.h"

#include <QApplication>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QFrame>
#include <QFileDialog>
#include <QCloseEvent>
#include <QMouseEvent>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPainterPath>

// ─────────────────────────────────────────────────────────────────────────────
// Custom IconButton: draws vector shapes using QPainter
// ─────────────────────────────────────────────────────────────────────────────

class IconButton : public QPushButton {
public:
    enum Icon { Play, Pause, Close, FastForward, PauseAll, Upload, Settings };
    
    IconButton(Icon icon, const QString& tooltip, QWidget* parent = nullptr)
        : QPushButton(parent), icon_(icon) {
        setFixedSize(36, 32);
        setToolTip(tooltip);
        setCursor(Qt::PointingHandCursor);
        setText(""); // NO text ever
        setStyleSheet(R"(
            QPushButton {
                background: #1c1c22;
                border: 1px solid rgba(255,255,255,0.1);
                border-radius: 8px;
            }
            QPushButton:hover { background: #2a2a32; border-color: rgba(255,255,255,0.2); }
            QPushButton:pressed { background: #222228; }
        )");
    }

protected:
    void paintEvent(QPaintEvent* e) override {
        QPushButton::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        
        bool hovered = underMouse();
        QColor c = hovered ? QColor("#ffffff") : QColor(255,255,255,165);

        // Special color for Close icon on hover
        if (icon_ == Close && hovered) c = QColor("#ff453a");

        QPen pen(c, 1.5f, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        
        QRectF r = rect();
        float cx = r.width()/2, cy = r.height()/2;

        switch(icon_) {
            case Play: {
                QPolygonF tri;
                tri << QPointF(cx-3.5, cy-4.5) << QPointF(cx+4.5, cy) << QPointF(cx-3.5, cy+4.5);
                p.setBrush(c); p.setPen(Qt::NoPen);
                p.drawPolygon(tri);
                break;
            }
            case Pause: {
                p.setBrush(c); p.setPen(Qt::NoPen);
                p.drawRoundedRect(QRectF(cx-4.5, cy-5, 3, 10), 1, 1);
                p.drawRoundedRect(QRectF(cx+1.5, cy-5, 3, 10), 1, 1);
                break;
            }
            case Close: {
                p.setPen(QPen(c, 1.6f, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(cx-4, cy-4), QPointF(cx+4, cy+4));
                p.drawLine(QPointF(cx+4, cy-4), QPointF(cx-4, cy+4));
                break;
            }
            case FastForward: {
                p.setBrush(c); p.setPen(Qt::NoPen);
                QPolygonF t1, t2;
                t1 << QPointF(cx-6, cy-4) << QPointF(cx-1, cy) << QPointF(cx-6, cy+4);
                t2 << QPointF(cx-1, cy-4) << QPointF(cx+4, cy) << QPointF(cx-1, cy+4);
                p.drawPolygon(t1); p.drawPolygon(t2);
                break;
            }
            case PauseAll: {
                p.setBrush(c); p.setPen(Qt::NoPen);
                p.drawRoundedRect(QRectF(cx-7, cy-4.5, 2.5, 9), 0.8, 0.8);
                p.drawRoundedRect(QRectF(cx-3.5, cy-4.5, 2.5, 9), 0.8, 0.8);
                p.drawRoundedRect(QRectF(cx+1, cy-4.5, 2.5, 9), 0.8, 0.8);
                p.drawRoundedRect(QRectF(cx+4.5, cy-4.5, 2.5, 9), 0.8, 0.8);
                break;
            }
            case Settings: {
                p.drawEllipse(QPointF(cx, cy), 5.5, 5.5);
                p.setPen(QPen(c, 2.5f, Qt::SolidLine, Qt::FlatCap));
                for(int i=0; i<8; i++) {
                    p.save();
                    p.translate(cx, cy);
                    p.rotate(i * 45);
                    p.drawLine(0, -6, 0, -8);
                    p.restore();
                }
                break;
            }
        }
    }
private:
    Icon icon_;
};

static QWidget* makeSep() {
    auto* container = new QWidget;
    auto* layout = new QHBoxLayout(container);
    layout->setContentsMargins(6, 0, 6, 0);
    layout->setSpacing(0);
    auto* sep = new QWidget;
    sep->setFixedSize(1, 20);
    sep->setStyleSheet("background: rgba(255,255,255,0.08);");
    layout->addWidget(sep);
    return container;
}

// ─── MainWindow ───────────────────────────────────────────────────────────────

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , manager_(new DownloadManager({}))
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setAttribute(Qt::WA_TranslucentBackground);
    resize(1060, 660);
    setMinimumSize(800, 500);

    setupUi();
    setupTray();
    setupConnections();
    applyTheme();

    // Fade-in animation
    auto* effect = new QGraphicsOpacityEffect(this);
    centralWidget()->setGraphicsEffect(effect);
    auto* anim = new QPropertyAnimation(effect, "opacity");
    anim->setDuration(350);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);

    refreshTimer_ = new QTimer(this);
    connect(refreshTimer_, &QTimer::timeout, this, &MainWindow::onRefreshTimer);
    refreshTimer_->start(500); // 2Hz like IDM
}

MainWindow::~MainWindow() {
    delete manager_;
}

void MainWindow::setupUi() {
    auto* central = new QWidget(this);
    central->setObjectName("centralWidget");
    setCentralWidget(central);

    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // ── Titlebar ──────────────────────────────────────────────────────────────
    auto* titlebar = new QWidget;
    titlebar->setObjectName("titlebar");
    titlebar->setFixedHeight(44);
    auto* tbLayout = new QHBoxLayout(titlebar);
    tbLayout->setContentsMargins(16, 0, 16, 0);
    tbLayout->setSpacing(0);

    // Logo
    auto* logoWidget = new QWidget;
    logoWidget->setFixedSize(24, 24);
    logoWidget->setStyleSheet("background:#0A84FF;border-radius:7px;");

    auto* titleGroup = new QHBoxLayout;
    titleGroup->setContentsMargins(4, 0, 0, 0); // margin-left: 4px
    titleGroup->setSpacing(10);
    titleGroup->addWidget(logoWidget);

    auto* nameGroup = new QVBoxLayout;
    nameGroup->setSpacing(8); // 8px vertical spacing
    auto* appName = new QLabel("Nexus");
    appName->setStyleSheet("color:#f0f0f5;font-size:15px;font-weight:600;");
    auto* appSub = new QLabel("MANAGER");
    appSub->setStyleSheet("color:#0A84FF;font-size:9px;font-weight:700;letter-spacing:3px;");
    nameGroup->addWidget(appName);
    nameGroup->addWidget(appSub);
    titleGroup->addLayout(nameGroup);

    tbLayout->addLayout(titleGroup);
    tbLayout->addStretch();

    // Window buttons
    auto* wbRed   = new QPushButton; wbRed->setFixedSize(13,13);
    auto* wbYellow= new QPushButton; wbYellow->setFixedSize(13,13);
    auto* wbGreen = new QPushButton; wbGreen->setFixedSize(13,13);
    wbRed->setStyleSheet("background:#ff5f57;border-radius:6px;border:0.5px solid rgba(0,0,0,0.3);");
    wbYellow->setStyleSheet("background:#febc2e;border-radius:6px;border:0.5px solid rgba(0,0,0,0.3);");
    wbGreen->setStyleSheet("background:#28c840;border-radius:6px;border:0.5px solid rgba(0,0,0,0.3);");
    connect(wbRed,    &QPushButton::clicked, this, &QMainWindow::close);
    connect(wbYellow, &QPushButton::clicked, this, &QMainWindow::showMinimized);
    connect(wbGreen,  &QPushButton::clicked, [this]{
        isMaximized() ? showNormal() : showMaximized();
    });

    auto* wbRow = new QHBoxLayout;
    wbRow->setSpacing(7);
    wbRow->addWidget(wbRed);
    wbRow->addWidget(wbYellow);
    wbRow->addWidget(wbGreen);
    tbLayout->addLayout(wbRow);

    rootLayout->addWidget(titlebar);

    // ── Toolbar ───────────────────────────────────────────────────────────────
    auto* toolbar = new QWidget;
    toolbar->setObjectName("toolbar");
    toolbar->setFixedHeight(46);
    auto* toolLayout = new QHBoxLayout(toolbar);
    toolLayout->setContentsMargins(14, 0, 14, 0);
    toolLayout->setSpacing(5);

    // Add URL button
    auto* addBtn = new QPushButton("  + Add URL");
    addBtn->setObjectName("addBtn");
    addBtn->setFixedHeight(30);
    addBtn->setCursor(Qt::PointingHandCursor);
    addBtn->setStyleSheet(R"(
        QPushButton {
            background: #0A84FF;
            color: white;
            border-radius: 8px;
            font-size: 13px;
            font-weight: 600;
            padding: 0 18px;
            border: none;
        }
        QPushButton:hover { background: #1a8fff; }
        QPushButton:pressed { background: #0070e0; }
    )");
    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddUrl);
    toolLayout->addWidget(addBtn);
    toolLayout->addWidget(makeSep());
    // Control buttons with vector icons
    auto* resumeBtn   = new IconButton(IconButton::Play,  "Resume",   toolbar);
    auto* pauseBtn    = new IconButton(IconButton::Pause, "Pause",    toolbar);
    auto* removeBtn   = new IconButton(IconButton::Close, "Remove (Del)", toolbar);
    removeBtn->setStyleSheet(removeBtn->styleSheet() + R"(
        QPushButton:hover { background: rgba(255,69,58,0.15); border-color: rgba(255,69,58,0.35); }
    )");

    connect(resumeBtn, &QPushButton::clicked, this, &MainWindow::onResume);
    connect(pauseBtn,  &QPushButton::clicked, this, &MainWindow::onPause);
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::onRemove);
    toolLayout->addWidget(resumeBtn);
    toolLayout->addWidget(pauseBtn);
    toolLayout->addWidget(removeBtn);
    toolLayout->addWidget(makeSep());

    auto* resumeAllBtn = new IconButton(IconButton::FastForward, "Resume all", toolbar);
    auto* pauseAllBtn  = new IconButton(IconButton::PauseAll,    "Pause all",  toolbar);
    auto* folderBtn    = new IconButton(IconButton::Upload,      "Open folder",toolbar);
    connect(resumeAllBtn, &QPushButton::clicked, this, &MainWindow::onResumeAll);
    connect(pauseAllBtn,  &QPushButton::clicked, this, &MainWindow::onPauseAll);
    connect(folderBtn,    &QPushButton::clicked, this, &MainWindow::onOpenFolder);
    toolLayout->addWidget(resumeAllBtn);
    toolLayout->addWidget(pauseAllBtn);
    toolLayout->addWidget(makeSep());
    toolLayout->addWidget(folderBtn);

    // Spacer pushes search to right
    toolLayout->addStretch();

    // Search bar
    auto* searchEdit = new QLineEdit;
    searchEdit->setObjectName("searchEdit");
    searchEdit->setPlaceholderText("Search downloads…");
    searchEdit->setFixedHeight(30);
    searchEdit->setFixedWidth(200);
    searchEdit->setStyleSheet(R"(
        QLineEdit {
            background: #141418;
            border: 1px solid rgba(255,255,255,0.06);
            border-radius: 8px;
            padding: 0 10px 0 32px;
            color: #f0f0f5;
            font-size: 12px;
        }
        QLineEdit:focus {
            border-color: rgba(255,255,255,0.18);
            background: #1c1c22;
        }
        QLineEdit::placeholder { color: rgba(255,255,255,0.2); }
    )");
    connect(searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearch);
    toolLayout->addWidget(searchEdit);
    toolLayout->addSpacing(4);

    // Gear button
    auto* gearBtn = new IconButton(IconButton::Settings, "Settings", toolbar);
    toolLayout->addWidget(gearBtn);

    rootLayout->addWidget(toolbar);

    // ── Main area ─────────────────────────────────────────────────────────────
    auto* mainArea = new QWidget;
    auto* mainLayout = new QHBoxLayout(mainArea);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // Sidebar
    sidebar_ = new SidebarWidget;
    mainLayout->addWidget(sidebar_);

    // Vertical separator
    auto* vSep = new QWidget;
    vSep->setFixedWidth(1);
    vSep->setStyleSheet("background: rgba(255,255,255,0.06);");
    mainLayout->addWidget(vSep);

    // Content: table + speed graph
    auto* contentWidget = new QWidget;
    auto* contentLayout = new QVBoxLayout(contentWidget);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    table_ = new DownloadTableWidget;
    contentLayout->addWidget(table_);

    // Bottom panel: speed graph
    auto* bottomPanel = new QWidget;
    bottomPanel->setObjectName("bottomPanel");
    bottomPanel->setFixedHeight(80);
    auto* bottomLayout = new QHBoxLayout(bottomPanel);
    bottomLayout->setContentsMargins(16, 10, 16, 10);
    bottomLayout->setSpacing(16);

    speedGraph_ = new SpeedGraphWidget;
    bottomLayout->addWidget(speedGraph_);

    contentLayout->addWidget(bottomPanel);
    mainLayout->addWidget(contentWidget, 1);

    rootLayout->addWidget(mainArea, 1);

    // ── Status bar ────────────────────────────────────────────────────────────
    auto* statusBar = new QWidget;
    statusBar->setObjectName("statusBar");
    statusBar->setFixedHeight(26);
    auto* sbLayout = new QHBoxLayout(statusBar);
    sbLayout->setContentsMargins(16, 0, 16, 0);
    sbLayout->setSpacing(0);

    auto makeSbLabel = [](const QColor& dotColor, const QString& text) -> QWidget* {
        auto* w = new QWidget;
        auto* l = new QHBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(5);
        auto* dot = new QWidget; dot->setFixedSize(5,5);
        dot->setStyleSheet(QString("background:%1;border-radius:2px;").arg(dotColor.name()));
        auto* lbl = new QLabel(text);
        lbl->setStyleSheet("color:rgba(255,255,255,0.2);font-size:10px;");
        l->addWidget(dot); l->addWidget(lbl);
        w->setContentsMargins(0,0,10,0);
        auto* sep = new QWidget; sep->setFixedSize(1,16);
        sep->setStyleSheet("background:rgba(255,255,255,0.06);");
        return w;
    };

    sbLayout->addWidget(makeSbLabel(Theme::blue(),  "0 active"));
    sbLayout->addWidget(makeSbLabel(Theme::amber(), "0 paused"));
    sbLayout->addWidget(makeSbLabel(Theme::green(), "0 done"));
    sbLayout->addWidget(makeSbLabel(Theme::red(),   "0 failed"));
    sbLayout->addStretch();

    QDir dl(manager_->getConfig().defaultDownloadDir.c_str());
    auto* pathLabel = new QLabel(dl.absolutePath());
    pathLabel->setStyleSheet("color:rgba(255,255,255,0.2);font-size:10px;");
    sbLayout->addWidget(pathLabel);

    rootLayout->addWidget(statusBar);
}

void MainWindow::setupConnections() {
    connect(sidebar_, &SidebarWidget::filterChanged,
            this, &MainWindow::onSidebarFilterChanged);

    // Progress callback — bridge to Qt signal (thread-safe via queued connection)
    manager_->setProgressCallback([this](const DownloadProgress& p) {
        QMetaObject::invokeMethod(this, [this, p]() {
            onProgressUpdate(p);
        }, Qt::QueuedConnection);
    });
}

void MainWindow::applyTheme() {
    qApp->setStyleSheet(Theme::stylesheet());

    centralWidget()->setStyleSheet(R"(
        #centralWidget {
            background: #08080b;
            border-radius: 14px;
            border: 1px solid rgba(255,255,255,0.06);
        }
        #titlebar  { background: #08080b; border-bottom: 1px solid rgba(255,255,255,0.06); }
        #toolbar   { background: #0e0e12; border-bottom: 1px solid rgba(255,255,255,0.06); }
        #bottomPanel { background: #0e0e12; border-top: 1px solid rgba(255,255,255,0.06); }
        #statusBar { background: #08080b; border-top: 1px solid rgba(255,255,255,0.06); }
    )");
}

void MainWindow::setupTray() {
    trayIcon_ = new QSystemTrayIcon(this);
    trayIcon_->setToolTip("NexusDM");

    trayMenu_ = new QMenu(this);
    trayMenu_->addAction("Show", this, &MainWindow::show);
    trayMenu_->addAction("Add URL", this, &MainWindow::onAddUrl);
    trayMenu_->addSeparator();
    trayMenu_->addAction("Quit", qApp, &QApplication::quit);
    trayIcon_->setContextMenu(trayMenu_);

    connect(trayIcon_, &QSystemTrayIcon::activated,
            this, &MainWindow::onTrayActivated);
    trayIcon_->show();
}

// ─── Slots ────────────────────────────────────────────────────────────────────

void MainWindow::onAddUrl() {
    AddUrlDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        QString url  = dlg.url();
        QString file = dlg.filename();
        QString dir  = dlg.saveDir();
        
        std::string id = manager_->addDownload(url.toStdString(), file.toStdString(), dir.toStdString());
        
        // Immediate UI feedback
        DownloadProgress p;
        p.id = id;
        p.status = DownloadStatus::Queued;
        p.percent = 0;
        p.totalBytes = 0;
        p.downloadedBytes = 0;
        p.speedBps = 0;
        p.etaSeconds = -1;
        
        QString displayFile = file;
        if (displayFile.isEmpty()) {
            displayFile = url.section('/', -1).section('?', 0, 0);
            if (displayFile.isEmpty() || displayFile.length() < 3) displayFile = "Detecting file...";
        }
        
        table_->upsertRow(p, url, displayFile);
    }
}

void MainWindow::onPause()     { manager_->pauseDownload(table_->selectedId().toStdString()); }
void MainWindow::onResume()    { manager_->resumeDownload(table_->selectedId().toStdString()); }
void MainWindow::onRemove()    { manager_->removeDownload(table_->selectedId().toStdString()); }
void MainWindow::onPauseAll()  { manager_->pauseAll(); }
void MainWindow::onResumeAll() { manager_->resumeAll(); }

void MainWindow::onOpenFolder() {
    QString dir = QString::fromStdString(manager_->getConfig().defaultDownloadDir);
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void MainWindow::onSearch(const QString& text) {
    searchText_ = text;
    table_->setFilter(currentFilter_, searchText_);
}

void MainWindow::onSidebarFilterChanged(const QString& filter) {
    currentFilter_ = filter;
    table_->setFilter(currentFilter_, searchText_);
}

void MainWindow::onProgressUpdate(const DownloadProgress& p) {
    auto task = manager_->getTask(p.id);
    if (!task) return;

    QString url  = QString::fromStdString(task->getUrl());
    QString file = QString::fromStdString(task->getOutputPath());
    QString fileName = QFileInfo(file).fileName();
    
    // If filename is just the directory or empty, fallback to the URL-based name
    if (fileName.isEmpty() || file == QString::fromStdString(task->getOutputPath())) {
        // Try to see if it was HLS/Ytdlp default
        if (file.endsWith("/") || file.endsWith("\\")) {
             fileName = url.section('/', -1).section('?', 0, 0);
        }
    }
    
    if (fileName.isEmpty()) fileName = "video.mp4"; // generic fallback for HLS/etc

    table_->upsertRow(p, url, fileName);
    speedGraph_->pushSample(p.speedBps);
    speedGraph_->setCurrentSpeed(p.speedBps);
    speedGraph_->setEta(p.etaSeconds);
    speedGraph_->setConnections(p.activeConnections);
}

void MainWindow::onRefreshTimer() {
    // Count by status
    int active=0, paused=0, done=0, failed=0, total=0;
    for (auto& id : manager_->getAllIds()) {
        total++;
        switch (manager_->getStatus(id)) {
            case DownloadStatus::Downloading:
            case DownloadStatus::Connecting:
            case DownloadStatus::Merging:   active++;  break;
            case DownloadStatus::Paused:    paused++;  break;
            case DownloadStatus::Completed: done++;    break;
            case DownloadStatus::Failed:    failed++;  break;
            default: break;
        }
    }
    sidebar_->updateCounts(active, paused, done, failed, total);
}

void MainWindow::onTrayActivated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::DoubleClick)
        isVisible() ? hide() : show();
}

// ─── Frameless window dragging ────────────────────────────────────────────────

void MainWindow::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && e->pos().y() < 44) {
        dragging_   = true;
        dragOffset_ = e->globalPosition().toPoint() - frameGeometry().topLeft();
    }
}

void MainWindow::mouseMoveEvent(QMouseEvent* e) {
    if (dragging_)
        move(e->globalPosition().toPoint() - dragOffset_);
}

void MainWindow::mouseReleaseEvent(QMouseEvent*) {
    dragging_ = false;
}

void MainWindow::closeEvent(QCloseEvent* e) {
    if (trayIcon_->isVisible()) {
        hide();
        e->ignore();
    }
}
