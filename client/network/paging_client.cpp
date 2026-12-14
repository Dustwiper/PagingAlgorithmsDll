#include "paging_client.h"
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QNetworkProxy>
#include <QTimer>
#include <QVariant>

namespace {
QNetworkRequest makeRequest(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         int(QNetworkRequest::ManualRedirectPolicy));
    request.setTransferTimeout(15000);
    return request;
}
}

PagingClient::PagingClient(QObject *parent) : QObject(parent)
{
    manager_.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
}

void PagingClient::checkConnection(const ConnectionConfig &config)
{
    watch(manager_.get(makeRequest(config.endpoint("/api/health"))), true);
}

void PagingClient::simulate(const ConnectionConfig &config, const SimulationInput &input)
{
    auto request = makeRequest(config.endpoint("/api/simulate"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    watch(manager_.post(request, QJsonDocument(input.toJson()).toJson(QJsonDocument::Compact)), false);
}

void PagingClient::watch(QNetworkReply *reply, bool health)
{
    // Absolute deadline in addition to the inactivity timeout.
    QTimer::singleShot(20000, reply, [reply] {
        if (reply->isRunning()) {
            reply->setProperty("deadlineExceeded", true);
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, health] {
        const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto bytes = reply->readAll();
        const auto networkError = reply->error();
        const auto networkMessage = reply->errorString();
        const bool timeout = reply->property("deadlineExceeded").toBool();
        reply->deleteLater();

        QJsonParseError parseError;
        const auto document = QJsonDocument::fromJson(bytes, &parseError);
        const bool jsonOk = parseError.error == QJsonParseError::NoError && document.isObject();
        const auto object = document.object();

        if (timeout) {
            emit requestFailed(QStringLiteral("Превышено время ожидания ответа сервера."));
            return;
        }
        if (status != 0 && status != 200) {
            const auto code = object.value("code").toString();
            const auto message = object.value("message").toString();
            const auto detail = jsonOk && !code.isEmpty()
                ? localizeError(code, message) + QStringLiteral(" [") + code + QStringLiteral("]")
                : QStringLiteral("Сервер отклонил запрос.");
            emit requestFailed(QStringLiteral("HTTP %1: %2").arg(status).arg(detail));
            return;
        }
        if (networkError != QNetworkReply::NoError || status != 200) {
            emit requestFailed(QStringLiteral("Ошибка сетевого подключения: %1").arg(networkMessage));
            return;
        }
        if (!jsonOk) {
            emit requestFailed(QStringLiteral("Сервер вернул некорректный JSON."));
            return;
        }
        if (health) {
            if (object.value("status").toString() == "ok") emit healthReceived();
            else emit requestFailed(QStringLiteral("Неожиданный ответ /api/health."));
        } else {
            emit simulationReceived(object);
        }
    });
}
