#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>

struct SimulationInput {
    QList<int> initialPages;
    QList<int> queryLine;
    int memoryFrames = 3;
    QJsonObject toJson() const;
};

struct IterationOutput {
    QList<int> currentMemoryState;
    int nextPage = 0;
    bool isPageFault = false;
};

struct AlgorithmResult {
    QList<IterationOutput> history;
    QString errorCode;
    QString errorMessage;
    bool ok() const { return errorCode.isEmpty(); }
};

// Invalid responses are represented as protocol errors for the affected algorithm.
AlgorithmResult parseAlgorithmResponse(const QJsonValue &value, const SimulationInput &input);
QString formatPages(const QList<int> &pages);
QString localizeError(const QString &code, const QString &fallback);
