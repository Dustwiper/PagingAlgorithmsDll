#pragma once

#include "config/connection_config.h"
#include "models/simulation_models.h"
#include <QObject>
#include <QNetworkAccessManager>
#include <QJsonObject>

class QNetworkReply;

class PagingClient final : public QObject {
    Q_OBJECT
public:
    explicit PagingClient(QObject *parent = nullptr);
    void checkConnection(const ConnectionConfig &config);
    void simulate(const ConnectionConfig &config, const SimulationInput &input);

signals:
    void healthReceived();
    void simulationReceived(const QJsonObject &response);
    void requestFailed(const QString &message);

private:
    void watch(QNetworkReply *reply, bool health);
    QNetworkAccessManager manager_;
};
