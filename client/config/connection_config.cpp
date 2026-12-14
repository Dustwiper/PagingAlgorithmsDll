#include "connection_config.h"
#include <QHostAddress>
#include <QSettings>

bool ConnectionConfig::isValid() const
{
    QHostAddress address;
    // Only explicit IP addresses and the local host name are accepted.
    if (port < 1 || port > 65535) return false;
    if (host.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0) return true;
    if (!address.setAddress(host) || !address.scopeId().isEmpty()) return false;
    return address != QHostAddress(QHostAddress::AnyIPv4)
        && address != QHostAddress(QHostAddress::AnyIPv6)
        && endpoint(QStringLiteral("/api/health")).isValid();
}

QUrl ConnectionConfig::endpoint(const QString &path) const
{
    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(host);
    url.setPort(port);
    url.setPath(path);
    return url;
}

QString ConnectionConfig::displayAddress() const
{
    return endpoint(QString()).authority();
}

ConnectionConfig ConnectionConfig::load()
{
    QSettings settings;
    ConnectionConfig config;
    config.host = settings.value("connection/host", config.host).toString();
    config.port = settings.value("connection/port", config.port).toInt();
    return config.isValid() ? config : ConnectionConfig{};
}

void ConnectionConfig::save() const
{
    QSettings settings;
    settings.setValue("connection/host", host);
    settings.setValue("connection/port", port);
}
