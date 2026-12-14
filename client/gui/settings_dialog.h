#pragma once

#include "config/connection_config.h"
#include <QDialog>

namespace Ui { class SettingsDialog; }

class SettingsDialog final : public QDialog {
public:
    explicit SettingsDialog(const ConnectionConfig &config, QWidget *parent = nullptr);
    ~SettingsDialog() override;
    ConnectionConfig config() const { return config_; }

private:
    void accept() override;
    Ui::SettingsDialog *ui;
    ConnectionConfig config_;
};
