#include "AddUrlDialog.h"
#include "Theme.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QDir>
#include <QGraphicsDropShadowEffect>
#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>

AddUrlDialog::AddUrlDialog(QWidget* parent) : QDialog(parent) {
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(520, 280);
    setModal(true);
    setupUi();
    applyTheme();

    // Fade in
    auto* eff = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(eff);
    auto* anim = new QPropertyAnimation(eff, "opacity");
    anim->setDuration(200);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void AddUrlDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    auto* card = new QWidget;
    card->setObjectName("dialogCard");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 20, 24, 20);
    cardLayout->setSpacing(14);

    // Title row
    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel("Add Download");
    title->setStyleSheet("font-size:15px;font-weight:600;color:#f0f0f5;");
    titleRow->addWidget(title);
    titleRow->addStretch();
    auto* closeBtn = new QPushButton("✕");
    closeBtn->setFixedSize(28, 28);
    closeBtn->setStyleSheet(R"(
        QPushButton { background:transparent; border:none; color:rgba(255,255,255,0.3); font-size:13px; border-radius:6px; }
        QPushButton:hover { background:rgba(255,255,255,0.08); color:#f0f0f5; }
    )");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    titleRow->addWidget(closeBtn);
    cardLayout->addLayout(titleRow);

    // URL field
    auto* urlLabel = new QLabel("URL");
    urlLabel->setStyleSheet("font-size:11px;font-weight:600;color:rgba(255,255,255,0.35);letter-spacing:1px;");
    urlEdit_ = new QLineEdit;
    urlEdit_->setPlaceholderText("https://example.com/file.zip");
    urlEdit_->setFixedHeight(36);
    connect(urlEdit_, &QLineEdit::textChanged, this, &AddUrlDialog::onUrlChanged);
    cardLayout->addWidget(urlLabel);
    cardLayout->addWidget(urlEdit_);

    // Filename + dir row
    auto* row2 = new QHBoxLayout;
    row2->setSpacing(10);

    auto* fnGroup = new QVBoxLayout;
    auto* fnLabel = new QLabel("Filename (optional)");
    fnLabel->setStyleSheet("font-size:11px;font-weight:600;color:rgba(255,255,255,0.35);letter-spacing:1px;");
    filenameEdit_ = new QLineEdit;
    filenameEdit_->setPlaceholderText("Auto-detect");
    filenameEdit_->setFixedHeight(36);
    fnGroup->addWidget(fnLabel);
    fnGroup->addWidget(filenameEdit_);
    row2->addLayout(fnGroup, 1);

    auto* dirGroup = new QVBoxLayout;
    auto* dirLabel = new QLabel("Save to");
    dirLabel->setStyleSheet("font-size:11px;font-weight:600;color:rgba(255,255,255,0.35);letter-spacing:1px;");
    auto* dirRow = new QHBoxLayout; dirRow->setSpacing(6);
    dirEdit_ = new QLineEdit;
    dirEdit_->setText(QDir::homePath() + "/Downloads");
    dirEdit_->setFixedHeight(36);
    browseBtn_ = new QPushButton("…");
    browseBtn_->setFixedSize(36, 36);
    browseBtn_->setStyleSheet(R"(
        QPushButton { background:#1c1c22; border:1px solid rgba(255,255,255,0.1); border-radius:8px; color:rgba(255,255,255,0.6); font-size:14px; }
        QPushButton:hover { background:#222228; color:#f0f0f5; }
    )");
    connect(browseBtn_, &QPushButton::clicked, this, &AddUrlDialog::onBrowse);
    dirRow->addWidget(dirEdit_);
    dirRow->addWidget(browseBtn_);
    dirGroup->addWidget(dirLabel);
    dirGroup->addLayout(dirRow);
    row2->addLayout(dirGroup, 1);

    cardLayout->addLayout(row2);

    // Error label
    errorLabel_ = new QLabel;
    errorLabel_->setStyleSheet("color:#ff453a;font-size:11px;");
    errorLabel_->setVisible(false);
    cardLayout->addWidget(errorLabel_);

    // Buttons
    auto* btnRow = new QHBoxLayout;
    btnRow->addStretch();
    cancelBtn_ = new QPushButton("Cancel");
    cancelBtn_->setFixedSize(90, 34);
    cancelBtn_->setStyleSheet(R"(
        QPushButton { background:#1c1c22; border:1px solid rgba(255,255,255,0.1); border-radius:8px; color:rgba(255,255,255,0.6); font-size:12px; font-weight:500; }
        QPushButton:hover { background:#222228; color:#f0f0f5; }
    )");
    connect(cancelBtn_, &QPushButton::clicked, this, &QDialog::reject);

    okBtn_ = new QPushButton("Download");
    okBtn_->setFixedSize(110, 34);
    okBtn_->setEnabled(false);
    okBtn_->setStyleSheet(R"(
        QPushButton { background:#0A84FF; border:none; border-radius:8px; color:white; font-size:12px; font-weight:600; }
        QPushButton:hover { background:#1a8fff; }
        QPushButton:pressed { background:#0070e0; }
        QPushButton:disabled { background:rgba(10,132,255,0.3); color:rgba(255,255,255,0.4); }
    )");
    connect(okBtn_, &QPushButton::clicked, this, &QDialog::accept);

    btnRow->addWidget(cancelBtn_);
    btnRow->addSpacing(8);
    btnRow->addWidget(okBtn_);
    cardLayout->addLayout(btnRow);

    root->addWidget(card);
}

void AddUrlDialog::applyTheme() {
    findChild<QWidget*>("dialogCard")->setStyleSheet(R"(
        #dialogCard {
            background: #0e0e12;
            border-radius: 14px;
            border: 1px solid rgba(255,255,255,0.08);
        }
    )");

    QString inputStyle = R"(
        QLineEdit {
            background: #141418;
            border: 1px solid rgba(255,255,255,0.08);
            border-radius: 8px;
            padding: 0 12px;
            color: #f0f0f5;
            font-size: 13px;
        }
        QLineEdit:focus {
            border-color: rgba(10,132,255,0.5);
            background: #1c1c22;
        }
    )";
    urlEdit_->setStyleSheet(inputStyle);
    filenameEdit_->setStyleSheet(inputStyle);
    dirEdit_->setStyleSheet(inputStyle);
}

void AddUrlDialog::onBrowse() {
    QString dir = QFileDialog::getExistingDirectory(
        this, "Select download folder", dirEdit_->text());
    if (!dir.isEmpty()) dirEdit_->setText(dir);
}

void AddUrlDialog::onUrlChanged(const QString& text) {
    bool valid = text.startsWith("http://") || text.startsWith("https://")
              || text.startsWith("ftp://");
    okBtn_->setEnabled(valid && !text.isEmpty());
    errorLabel_->setVisible(!valid && !text.isEmpty());
    if (!valid && !text.isEmpty())
        errorLabel_->setText("Please enter a valid URL (http/https/ftp)");
}

QString AddUrlDialog::url()      const { return urlEdit_->text().trimmed(); }
QString AddUrlDialog::filename() const { return filenameEdit_->text().trimmed(); }
QString AddUrlDialog::saveDir()  const { return dirEdit_->text().trimmed(); }
