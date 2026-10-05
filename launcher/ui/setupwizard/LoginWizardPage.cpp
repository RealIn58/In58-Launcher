#include "LoginWizardPage.h"
#include "minecraft/auth/AccountList.h"
#include "minecraft/auth/MinecraftAccount.h"
#include "minecraft/auth/AccountData.h"
#include "ui/dialogs/MSALoginDialog.h"
#include "ui_LoginWizardPage.h"

#include "Application.h"

#include <QMessageBox>
#include <cstdlib>

LoginWizardPage::LoginWizardPage(QWidget* parent) : BaseWizardPage(parent), ui(new Ui::LoginWizardPage)
{
    ui->setupUi(this);
}

LoginWizardPage::~LoginWizardPage()
{
    delete ui;
}

void LoginWizardPage::initializePage()
{
    // 시크릿 코드 입력 상태에 따라 마침 버튼 활성화/비활성화
    connect(ui->secretCodeLineEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
        wizard()->button(QWizard::FinishButton)->setEnabled(!text.trimmed().isEmpty());
    });
    
    // 초기에는 마침 버튼 비활성화
    if (wizard()) {
        wizard()->button(QWizard::FinishButton)->setEnabled(false);
        
        // X 버튼 누르면 프로세스 종료
        connect(wizard(), &QDialog::rejected, this, []() {
            std::exit(0);
        }, Qt::UniqueConnection);
    }
}

bool LoginWizardPage::validatePage()
{
    QString secretCode = ui->secretCodeLineEdit->text().trimmed();
    qDebug() << "validatePage called, secret code:" << secretCode;

    if (!secretCode.isEmpty()) {
        if (secretCode == "freeminecraft") {
            qDebug() << "Secret code correct, creating freeminecraft account";
            auto accounts = APPLICATION->accounts();
            
            for (int i = accounts->count() - 1; i >= 0; --i) {
                auto acc = accounts->at(i);
                if (acc && acc->accountType() == AccountType::Offline && acc->profileName() == "freeminecraft") {
                    qDebug() << "Removing existing freeminecraft account";
                    accounts->removeAccount(accounts->index(i));
                }
            }

            auto offlineAccount = MinecraftAccount::createOffline("freeminecraft");
            accounts->addAccount(offlineAccount);
            accounts->setDefaultAccount(offlineAccount);
            bool saved = accounts->saveList();
            qDebug() << "Account saved:" << saved;
            return true;
        }

        qDebug() << "Secret code incorrect";
        QMessageBox::warning(this, "Error", "The secret code is incorrect.");
        return false;
    }

    qDebug() << "No secret code entered, not proceeding";
    return false;
}

void LoginWizardPage::retranslate()
{
    ui->retranslateUi(this);
}

void LoginWizardPage::on_pushButton_clicked()
{
    QString secretCode = ui->secretCodeLineEdit->text().trimmed();

    if (!secretCode.isEmpty()) {
        if (secretCode == "freeminecraft") {
            auto accounts = APPLICATION->accounts();
            
            for (int i = accounts->count() - 1; i >= 0; --i) {
                auto acc = accounts->at(i);
                if (acc && acc->accountType() == AccountType::Offline && acc->profileName() == "freeminecraft") {
                    accounts->removeAccount(accounts->index(i));
                }
            }

            auto offlineAccount = MinecraftAccount::createOffline("freeminecraft");
            accounts->addAccount(offlineAccount);
            accounts->setDefaultAccount(offlineAccount);
            accounts->saveList();
            
            if (wizard()->currentId() == wizard()->pageIds().last()) {
                wizard()->accept();
            } else {
                wizard()->next();
            }
            return;
        }

        QMessageBox::warning(this, "Error", "The secret code is incorrect.");
        return;
    }

    wizard()->hide();
    auto account = MSALoginDialog::newAccount(nullptr);
    wizard()->show();

    if (account) {
        auto accounts = APPLICATION->accounts();

        for (int i = accounts->count() - 1; i >= 0; --i) {
            auto acc = accounts->at(i);
            if (acc && acc->accountType() == AccountType::Offline && acc->profileName() == "freeminecraft") {
                accounts->removeAccount(accounts->index(i));
            }
        }

        accounts->addAccount(account);
        accounts->setDefaultAccount(account);
        accounts->saveList();

        if (wizard()->currentId() == wizard()->pageIds().last()) {
            wizard()->accept();
        } else {
            wizard()->next();
        }
    }
}