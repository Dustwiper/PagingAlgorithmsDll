#pragma once

#include <QString>
#include <QUrl>

struct ConnectionConfig {
    QString host = QStringLiteral("127.0.0.1");
    int port = 8080;

    bool isValid() const;
    QUrl endpoint(const QString &path) const;
    QString displayAddress() const;
    static ConnectionConfig load();
    void save() const;
};
