#pragma once

#include <QDialog>

class QCloseEvent;

namespace Ui {
class UpdateAvailableDialog;
}

class UpdateAvailableDialog : public QDialog {
    Q_OBJECT

public:
    enum ResultCode {
        Install = 10,
        DontInstall = 11,
        Skip = 12,
        ExitLauncher = 13,
    };

    explicit UpdateAvailableDialog(
        const QString& currentVersion,
        const QString& availableVersion,
        const QString& releaseNotes,
        QWidget* parent = nullptr,
        bool mandatory = false,
        bool policyUpdate = false);

    ~UpdateAvailableDialog() override;

public slots:
    void reject() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    Ui::UpdateAvailableDialog* ui;

    bool m_mandatory = false;
    bool m_policyUpdate = false;
};