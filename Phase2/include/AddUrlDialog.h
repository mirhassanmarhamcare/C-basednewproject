#pragma once
#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>

class AddUrlDialog : public QDialog {
    Q_OBJECT
public:
    explicit AddUrlDialog(QWidget* parent = nullptr);

    QString url()      const;
    QString filename() const;
    QString saveDir()  const;

private slots:
    void onBrowse();
    void onUrlChanged(const QString& text);

private:
    void setupUi();
    void applyTheme();

    QLineEdit*   urlEdit_;
    QLineEdit*   filenameEdit_;
    QLineEdit*   dirEdit_;
    QPushButton* browseBtn_;
    QPushButton* okBtn_;
    QPushButton* cancelBtn_;
    QLabel*      errorLabel_;
};
