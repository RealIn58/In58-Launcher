#include "LanguageSelectionWidget.h"

#include <QCheckBox>
#include <QHeaderView>
#include <QLabel>
#include <QTreeView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include "Application.h"
#include "settings/SettingsObject.h"
#include "BuildConfig.h"
#include "settings/Setting.h"
#include "translations/TranslationsModel.h"
#include "FileSystem.h"
#include "DesktopServices.h"

LanguageSelectionWidget::LanguageSelectionWidget(QWidget* parent) : QWidget(parent)
{
    verticalLayout = new QVBoxLayout(this);
    verticalLayout->setObjectName(QStringLiteral("verticalLayout"));
    languageView = new QTreeView(this);
    languageView->setObjectName(QStringLiteral("languageView"));
    languageView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    languageView->setAlternatingRowColors(true);
    languageView->setRootIsDecorated(false);
    languageView->setItemsExpandable(false);
    languageView->setWordWrap(true);
    languageView->header()->setCascadingSectionResizes(true);
    languageView->header()->setStretchLastSection(false);
    verticalLayout->addWidget(languageView);

    downloadLayout = new QHBoxLayout();
    downloadLayout->setContentsMargins(0, 0, 0, 0);

    downloadLabel = new QLabel(this);
    downloadLabel->setObjectName(QStringLiteral("downloadLabel"));
    downloadLabel->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    downloadLabel->setOpenExternalLinks(true);
    downloadLabel->setWordWrap(false);
    downloadLayout->addWidget(downloadLabel);

    folderButton = new QPushButton(tr("Open Folder"), this);
    folderButton->setMaximumWidth(100);
    connect(folderButton, &QPushButton::clicked, [this]() {
        const auto translationsPath = FS::PathCombine(APPLICATION->dataRoot(), "translations");
        FS::ensureFolderPathExists(translationsPath);
        DesktopServices::openPath(translationsPath);
    });
    downloadLayout->addWidget(folderButton);
    downloadLayout->addStretch();

    verticalLayout->addLayout(downloadLayout);

    formatCheckbox = new QCheckBox(this);
    formatCheckbox->setObjectName(QStringLiteral("formatCheckbox"));
    formatCheckbox->setCheckState(APPLICATION->settings()->get("UseSystemLocale").toBool() ? Qt::Checked : Qt::Unchecked);
    connect(formatCheckbox, &QCheckBox::stateChanged,
            [this]() { APPLICATION->translations()->setUseSystemLocale(formatCheckbox->isChecked()); });
    verticalLayout->addWidget(formatCheckbox);

    auto translations = APPLICATION->translations();
    auto index = translations->selectedIndex();
    languageView->setModel(translations);
    languageView->setCurrentIndex(index);
    languageView->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    languageView->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    connect(languageView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &LanguageSelectionWidget::languageRowChanged);
    verticalLayout->setContentsMargins(0, 0, 0, 0);

    auto language_setting = APPLICATION->settings()->getSetting("Language");
    connect(language_setting.get(), &Setting::SettingChanged, this, &LanguageSelectionWidget::languageSettingChanged);
}

QString LanguageSelectionWidget::getSelectedLanguageKey() const
{
    auto translations = APPLICATION->translations();
    return translations->data(languageView->currentIndex(), Qt::UserRole).toString();
}

void LanguageSelectionWidget::retranslate()
{
    QString downloadText = tr("<a href=\"%1\">Download Translation File</a>")
                           .arg(BuildConfig.TRANSLATIONS_URL);
    downloadLabel->setText(downloadText);
    formatCheckbox->setText(tr("Use system regional standards"));
    if (folderButton) {
        folderButton->setText(tr("Open Folder"));
    }
}

void LanguageSelectionWidget::languageRowChanged(const QModelIndex& current, const QModelIndex& previous)
{
    if (current == previous) {
        return;
    }
    auto translations = APPLICATION->translations();
    QString key = translations->data(current, Qt::UserRole).toString();
    if (translations->selectLanguage(key)) {
        // The language is applied immediately, so persist the same successful
        // selection instead of letting a later settings refresh restore English.
        APPLICATION->settings()->set("Language", translations->selectedLanguage());
        translations->updateLanguage(key);
        emit languageWasChanged();
    }
}

void LanguageSelectionWidget::languageSettingChanged(const Setting&, const QVariant&)
{
    auto translations = APPLICATION->translations();
    auto index = translations->selectedIndex();
    languageView->setCurrentIndex(index);
}
