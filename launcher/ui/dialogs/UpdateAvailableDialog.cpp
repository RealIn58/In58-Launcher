#include "UpdateAvailableDialog.h"

#include <QCloseEvent>
#include <QIcon>
#include <QPushButton>

#include "BuildConfig.h"
#include "Markdown.h"
#include "StringUtils.h"
#include "ui_UpdateAvailableDialog.h"

UpdateAvailableDialog::UpdateAvailableDialog(
    const QString& currentVersion,
    const QString& availableVersion,
    const QString& releaseNotes,
    QWidget* parent,
    bool mandatory,
    bool policyUpdate)
    : QDialog(parent),
      ui(new Ui::UpdateAvailableDialog),
      m_mandatory(mandatory),
      m_policyUpdate(policyUpdate)
{
    ui->setupUi(this);

    const QString launcherName = BuildConfig.LAUNCHER_DISPLAYNAME;

    ui->headerLabel->setText(
        tr("A new version of %1 is available!").arg(launcherName));

    ui->versionAvailableLabel->setText(
        tr("Version %1 is now available - you have %2. Would you like to download it now?")
            .arg(availableVersion, currentVersion));

    ui->icon->setPixmap(
        QIcon::fromTheme(QStringLiteral("checkupdate")).pixmap(64));

    const auto releaseNotesHtml = markdownToHTML(releaseNotes);

    ui->releaseNotes->setHtml(
        StringUtils::htmlListPatch(releaseNotesHtml));

    ui->releaseNotes->setOpenExternalLinks(true);

    if (m_policyUpdate) {
        if (m_mandatory) {
            setWindowTitle(tr("Mandatory Update"));

            ui->headerLabel->setText(
                tr("A mandatory update is required."));

            ui->headerLabel->setStyleSheet(
                QStringLiteral("color: #E53935;"));

            ui->versionAvailableLabel->setText(
                tr("Version %1 is available. You must install this update before you can continue using the launcher.")
                    .arg(availableVersion));

            ui->delayButton->setText(
                tr("Exit Launcher"));
        } else {
            setWindowTitle(tr("Update Available"));

            ui->headerLabel->setText(
                tr("A new version of %1 is available!")
                    .arg(launcherName));

            ui->headerLabel->setStyleSheet(
                QStringLiteral("color: #43A047;"));

            ui->versionAvailableLabel->setText(
                tr("Version %1 is now available. You are currently using version %2.")
                    .arg(availableVersion, currentVersion));

            ui->delayButton->setText(
                tr("Update Later"));
        }
    }

    if (m_mandatory || m_policyUpdate) {
        ui->skipButton->hide();
    }

    connect(
        ui->skipButton,
        &QPushButton::clicked,
        this,
        [this]() {
            if (m_policyUpdate || m_mandatory) {
                return;
            }

            done(ResultCode::Skip);
        });

    connect(
        ui->delayButton,
        &QPushButton::clicked,
        this,
        [this]() {
            if (m_mandatory) {
                done(ResultCode::ExitLauncher);
            } else {
                done(ResultCode::DontInstall);
            }
        });

    connect(
        ui->installButton,
        &QPushButton::clicked,
        this,
        [this]() {
            done(ResultCode::Install);
        });
}

UpdateAvailableDialog::~UpdateAvailableDialog()
{
    delete ui;
}

void UpdateAvailableDialog::reject()
{
    if (m_mandatory) {
        return;
    }

    QDialog::reject();
}

void UpdateAvailableDialog::closeEvent(QCloseEvent* event)
{
    if (m_mandatory) {
        event->ignore();
        return;
    }

    QDialog::closeEvent(event);
}