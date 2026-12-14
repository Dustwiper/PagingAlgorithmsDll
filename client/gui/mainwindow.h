#pragma once

#include "config/connection_config.h"
#include "models/simulation_models.h"
#include "network/paging_client.h"
#include <QMainWindow>

class QLabel;
class QTableWidget;
namespace Ui { class MainWindow; }

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void openSettings();
    void checkConnection();
    void startSimulation();
    void setBusy(bool busy);
    void clearResults();
    void setConnectionStatus(const QString &message);
    void showResult(const AlgorithmResult &result, QTableWidget *table, QLabel *summary);
    void receiveSimulation(const QJsonObject &response);

    Ui::MainWindow *ui;
    ConnectionConfig config_;
    PagingClient client_;
    SimulationInput lastInput_;
    bool busy_ = false;
};
