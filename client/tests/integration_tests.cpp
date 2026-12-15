#include "network/paging_client.h"
#include "models/simulation_models.h"
#include "config/connection_config.h"

#include <QtTest>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QFileInfo>
#include <QDebug>

namespace {
struct Reply {
    int success = 0;
    int failure = 0;
    QJsonObject data;
    QString error;
};

// Monitor both signals: an error must not cause a full success-signal timeout.
Reply request(PagingClient &client, const ConnectionConfig &config, const SimulationInput *input = nullptr,
              int timeoutMs = 25000)
{
    QSignalSpy good(&client, &PagingClient::simulationReceived);
    QSignalSpy health(&client, &PagingClient::healthReceived);
    QSignalSpy bad(&client, &PagingClient::requestFailed);
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(&client, &PagingClient::simulationReceived, &loop, &QEventLoop::quit);
    QObject::connect(&client, &PagingClient::healthReceived, &loop, &QEventLoop::quit);
    QObject::connect(&client, &PagingClient::requestFailed, &loop, &QEventLoop::quit);
    if (input) client.simulate(config, *input);
    else client.checkConnection(config);
    if (good.isEmpty() && health.isEmpty() && bad.isEmpty()) {
        timer.start(timeoutMs);
        loop.exec();
    }
    Reply r;
    r.success = int(input ? good.count() : health.count());
    r.failure = int(bad.count());
    if (!good.isEmpty()) r.data = good.first().first().value<QJsonObject>();
    if (!bad.isEmpty()) r.error = bad.first().first().toString();
    if (r.success == 0 && r.failure == 0) r.error = QStringLiteral("test timeout: no signal");
    return r;
}

Reply request(const ConnectionConfig &config, const SimulationInput *input = nullptr, int timeoutMs = 25000) {
    PagingClient client;
    return request(client, config, input, timeoutMs);
}

bool succeeded(const Reply &r) { return r.success == 1 && r.failure == 0; }
bool failed(const Reply &r) { return r.success == 0 && r.failure == 1 && !r.error.isEmpty(); }
QString describe(const Reply &r) {
    return QStringLiteral("success=%1; failure=%2; message=%3").arg(r.success).arg(r.failure).arg(r.error);
}
void report(const char *id, const QString &actual) { qInfo().noquote() << "REPORT" << id << actual; }

ConnectionConfig localConfig(int port) {
    ConnectionConfig config;
    config.host = QStringLiteral("127.0.0.1");
    config.port = port;
    return config;
}
int freePort() {
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0)) return 0;
    return probe.serverPort(); // Released on destruction; small bind race is possible.
}
SimulationInput sample() {
    SimulationInput input;
    input.initialPages = {1,2};
    input.queryLine = {1,2,3,1,4,1};
    input.memoryFrames = 3;
    return input;
}
int faults(const AlgorithmResult &r) {
    int count = 0;
    for (qsizetype i=0; i+1<r.history.size(); ++i) if (r.history.at(i).isPageFault) ++count;
    return count;
}
QString describeAlgorithm(const AlgorithmResult &r) {
    if (!r.ok()) return r.errorCode;
    if (r.history.isEmpty()) return QStringLiteral("empty history");
    return QStringLiteral("rows=%1, faults=%2, final=[%3]")
        .arg(r.history.size()).arg(faults(r)).arg(formatPages(r.history.last().currentMemoryState));
}

// This fixture intentionally emulates only a response that normal input validation
// cannot reliably produce: FIFO succeeds while LRU fails.
class PartialResponseServer : public QObject {
public:
    QTcpServer server;
    explicit PartialResponseServer(QObject *parent = nullptr) : QObject(parent) {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (auto *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                auto consume = [socket] {
                    QByteArray data = socket->property("buffer").toByteArray() + socket->readAll();
                    socket->setProperty("buffer", data);
                    const auto end = data.indexOf("\r\n\r\n");
                    if (end < 0 || socket->property("answered").toBool()) return;
                    int length = -1;
                    for (auto line : data.left(end).split('\n')) {
                        if (line.toLower().startsWith("content-length:")) {
                            bool ok = false;
                            length = line.mid(15).trimmed().toInt(&ok);
                            if (!ok) length = -1;
                        }
                    }
                    if (length < 0 || data.size() < end + 4 + length) return;
                    socket->setProperty("answered", true);
                    const QByteArray body = R"({"fifo":{"output":{"iterationsHistory":[{"currentMemoryState":[],"nextPage":1,"isPageFault":true},{"currentMemoryState":[1],"nextPage":0,"isPageFault":false}]},"error":null},"lru":{"output":null,"error":{"code":"INTERNAL_ERROR","message":"injected failure"}}})";
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    socket->disconnectFromHost();
                };
                connect(socket, &QTcpSocket::readyRead, socket, consume);
                consume();
            }
        });
    }
};
}

class ClientIntegrationTests : public QObject {
    Q_OBJECT
    QProcess server_;
    ConnectionConfig config_;
    QString binary_;

    bool startServer(QProcess &process, const ConnectionConfig &config) {
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(binary_, {QStringLiteral("-addr"), config.displayAddress()});
        if (!process.waitForStarted(5000)) return false;
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 5000 && process.state() != QProcess::NotRunning) {
            const auto response = request(config, nullptr, 300);
            if (succeeded(response) && process.state() == QProcess::Running) return true;
            QTest::qWait(50);
        }
        qWarning().noquote() << process.readAll();
        return false;
    }
    void stopServer(QProcess &process) {
        if (process.state() == QProcess::NotRunning) return;
        process.terminate();
        if (!process.waitForFinished(3000)) {
            process.kill();
            process.waitForFinished(3000);
        }
    }
private slots:
    void initTestCase() {
        binary_ = qEnvironmentVariable("PAGING_SERVER_BIN");
        QVERIFY2(QFileInfo(binary_).isExecutable(), "Set PAGING_SERVER_BIN to the compiled Go server");
        const int port = freePort();
        QVERIFY(port > 0);
        config_ = localConfig(port);
        QVERIFY2(startServer(server_, config_), "Go server did not start or health check failed");
    }
    void cleanupTestCase() { stopServer(server_); }

    void INT25_Health() {
        auto r = request(config_);
        report("INT-25", describe(r));
        QVERIFY2(succeeded(r), qPrintable(describe(r)));
    }
    void INT26_Simulation() {
        const auto input = sample();
        const auto r = request(config_, &input);
        QVERIFY2(succeeded(r), qPrintable(describe(r)));
        const auto fifo = parseAlgorithmResponse(r.data.value("fifo"), input);
        const auto lru = parseAlgorithmResponse(r.data.value("lru"), input);
        report("INT-26", "FIFO: " + describeAlgorithm(fifo) + "; LRU: " + describeAlgorithm(lru));
        QVERIFY(fifo.ok()); QVERIFY(lru.ok());
        QCOMPARE(fifo.history.size(), qsizetype(7));
        QCOMPARE(lru.history.size(), qsizetype(7));
        QCOMPARE(faults(fifo), 3); QCOMPARE(faults(lru), 2);
        QCOMPARE(fifo.history.last().currentMemoryState, (QList<int>{4,1,3}));
        QCOMPARE(lru.history.last().currentMemoryState, (QList<int>{3,4,1}));
    }
    void INT27_DeserializeHistory() {
        const auto input = sample();
        const auto r = request(config_, &input);
        QVERIFY2(succeeded(r), qPrintable(describe(r)));
        const auto fifo = parseAlgorithmResponse(r.data.value("fifo"), input);
        const auto lru = parseAlgorithmResponse(r.data.value("lru"), input);
        QVERIFY(fifo.ok()); QVERIFY(lru.ok());
        const QList<QList<int>> f{{1,2},{1,2},{1,2},{1,2,3},{1,2,3},{4,2,3},{4,1,3}};
        const QList<QList<int>> l{{1,2},{2,1},{1,2},{1,2,3},{2,3,1},{3,1,4},{3,4,1}};
        const QList<bool> ff{false,false,true,false,true,true,false};
        const QList<bool> lf{false,false,true,false,true,false,false};
        QCOMPARE(fifo.history.size(), f.size()); QCOMPARE(lru.history.size(), l.size());
        for (qsizetype i=0; i<f.size(); ++i) {
            const int page = i<input.queryLine.size() ? input.queryLine.at(i) : 0;
            QCOMPARE(fifo.history.at(i).currentMemoryState, f.at(i));
            QCOMPARE(lru.history.at(i).currentMemoryState, l.at(i));
            QCOMPARE(fifo.history.at(i).nextPage, page); QCOMPARE(lru.history.at(i).nextPage, page);
            QCOMPARE(fifo.history.at(i).isPageFault, ff.at(i)); QCOMPARE(lru.history.at(i).isPageFault, lf.at(i));
        }
        report("INT-27", QStringLiteral("%1 FIFO rows and %2 LRU rows matched exactly").arg(fifo.history.size()).arg(lru.history.size()));
    }
    void INT28_AlgorithmErrors() {
        auto input = sample(); input.initialPages = {1,1};
        const auto r = request(config_, &input);
        QVERIFY2(succeeded(r), qPrintable(describe(r)));
        const auto fifo = parseAlgorithmResponse(r.data.value("fifo"), input);
        const auto lru = parseAlgorithmResponse(r.data.value("lru"), input);
        report("INT-28", "FIFO: " + fifo.errorCode + "; LRU: " + lru.errorCode);
        QCOMPARE(fifo.errorCode, QStringLiteral("DUPLICATE_PAGES"));
        QCOMPARE(lru.errorCode, QStringLiteral("DUPLICATE_PAGES"));
        QVERIFY(!fifo.errorMessage.isEmpty()); QVERIFY(!lru.errorMessage.isEmpty());
        QVERIFY(fifo.history.isEmpty()); QVERIFY(lru.history.isEmpty());
    }
    void INT29_UnavailableServer() {
        const int port = freePort(); QVERIFY(port > 0);
        const auto r = request(localConfig(port));
        report("INT-29", describe(r));
        QVERIFY2(failed(r), qPrintable(describe(r)));
    }
    void INT30_ChangePort() {
        QProcess second;
        const int port = freePort(); QVERIFY(port > 0); QVERIFY(port != config_.port);
        const auto other = localConfig(port);
        const bool started = startServer(second, other);
        if (!started) { stopServer(second); QFAIL("second Go server failed to start"); }
        // A single client first connects to the second port. After that server
        // stops, it must honor the new config and reach the original process.
        PagingClient client;
        const auto first = request(client, other);
        stopServer(second);
        const auto next = request(client, config_);
        report("INT-30", QStringLiteral("ports=%1,%2; first=%3; second=%4; failures=%5")
            .arg(other.port).arg(config_.port).arg(first.success).arg(next.success).arg(first.failure + next.failure));
        QVERIFY2(succeeded(first), qPrintable(describe(first)));
        QVERIFY2(succeeded(next), qPrintable(describe(next)));
    }
    void INT31_Reconnect() {
        PagingClient client;
        const auto before = request(client, config_);
        stopServer(server_);
        const auto during = request(client, config_);
        const bool restarted = startServer(server_, config_);
        const auto after = restarted ? request(client, config_) : Reply{};
        report("INT-31", QStringLiteral("before=%1; stopped=%2; restarted=%3; after=%4").arg(before.success).arg(during.failure).arg(restarted).arg(after.success));
        QVERIFY(succeeded(before)); QVERIFY2(failed(during), qPrintable(describe(during)));
        QVERIFY(restarted); QVERIFY2(succeeded(after), qPrintable(describe(after)));
    }
    void INT32_PartialSuccess() {
        PartialResponseServer stub;
        QVERIFY(stub.server.listen(QHostAddress::LocalHost, 0));
        SimulationInput input; input.memoryFrames = 1; input.queryLine = {1};
        const auto r = request(localConfig(stub.server.serverPort()), &input);
        QVERIFY2(succeeded(r), qPrintable(describe(r)));
        const auto fifo = parseAlgorithmResponse(r.data.value("fifo"), input);
        const auto lru = parseAlgorithmResponse(r.data.value("lru"), input);
        report("INT-32", "FIFO: " + describeAlgorithm(fifo) + "; LRU: " + lru.errorCode + " (injected response)");
        QVERIFY(fifo.ok()); QCOMPARE(fifo.history.size(), qsizetype(2)); QCOMPARE(faults(fifo), 1);
        QCOMPARE(fifo.history.last().currentMemoryState, (QList<int>{1}));
        QCOMPARE(lru.errorCode, QStringLiteral("INTERNAL_ERROR"));
        QCOMPARE(lru.errorMessage, QStringLiteral("injected failure")); QVERIFY(lru.history.isEmpty());
    }
};
QTEST_GUILESS_MAIN(ClientIntegrationTests)
#include "integration_tests.moc"
