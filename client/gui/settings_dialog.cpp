#include "settings_dialog.h"
#include "ui_settings_dialog.h"
#include <QMessageBox>

SettingsDialog::SettingsDialog(const ConnectionConfig &config, QWidget *parent)
    : QDialog(parent), ui(new Ui::SettingsDialog), config_(config)
{
    ui->setupUi(this);
    ui->hostEdit->setText(config.host);
    ui->portSpin->setValue(config.port);
    connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

SettingsDialog::~SettingsDialog() { delete ui; }

void SettingsDialog::accept()
{
    ConnectionConfig candidate;
    candidate.host = ui->hostEdit->text().trimmed();
    candidate.port = ui->portSpin->value();
    if (!candidate.isValid()) {
        QMessageBox::warning(this, QStringLiteral("Неверный адрес"),
            QStringLiteral("Введите IP-адрес сервера (IPv4 или IPv6 без квадратных скобок) "
                           "либо localhost. Адрес 0.0.0.0 не является адресом подключения."));
        return;
    }
    config_ = candidate;
    QDialog::accept();
}
