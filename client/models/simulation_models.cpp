#include "simulation_models.h"
#include <QJsonArray>
#include <QJsonValue>
#include <QStringList>
#include <limits>

namespace {
QJsonArray toArray(const QList<int> &pages)
{
    QJsonArray array;
    for (int page : pages) array.append(page);
    return array;
}

bool readInt(const QJsonValue &value, int &out)
{
    if (!value.isDouble()) return false;
    constexpr qint64 invalid = std::numeric_limits<qint64>::min();
    const qint64 number = value.toInteger(invalid);
    if (number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max())
        return false;
    out = static_cast<int>(number);
    return true;
}

AlgorithmResult invalidResponse()
{
    AlgorithmResult result;
    result.errorCode = "INVALID_RESPONSE";
    result.errorMessage = QStringLiteral("Нарушен формат ответа сервера.");
    return result;
}
}

QJsonObject SimulationInput::toJson() const
{
    return {{"initialPages", toArray(initialPages)},
            {"queryLine", toArray(queryLine)},
            {"memoryFrames", memoryFrames}};
}

AlgorithmResult parseAlgorithmResponse(const QJsonValue &value, const SimulationInput &input)
{
    if (!value.isObject()) return invalidResponse();
    const auto object = value.toObject();
    const auto error = object.value("error");
    const auto output = object.value("output");
    AlgorithmResult result;

    if (error.isObject() && output.isNull()) {
        const auto e = error.toObject();
        if (!e.value("code").isString() || e.value("code").toString().isEmpty()
            || !e.value("message").isString()) return invalidResponse();
        result.errorCode = e.value("code").toString();
        result.errorMessage = e.value("message").toString();
        return result;
    }
    if (!error.isNull() || !output.isObject()) return invalidResponse();
    const auto historyValue = output.toObject().value("iterationsHistory");
    if (!historyValue.isArray()) return invalidResponse();
    const auto history = historyValue.toArray();
    if (history.size() != input.queryLine.size() + 1) return invalidResponse();

    for (qsizetype i = 0; i < history.size(); ++i) {
        if (!history.at(i).isObject()) return invalidResponse();
        const auto row = history.at(i).toObject();
        const auto memory = row.value("currentMemoryState");
        const auto fault = row.value("isPageFault");
        IterationOutput iteration;
        if (!memory.isArray() || !fault.isBool() || !readInt(row.value("nextPage"), iteration.nextPage))
            return invalidResponse();
        const auto pages = memory.toArray();
        if (pages.size() > input.memoryFrames) return invalidResponse();
        for (const auto &pageValue : pages) {
            int page = 0;
            if (!readInt(pageValue, page)) return invalidResponse();
            iteration.currentMemoryState.append(page);
        }
        iteration.isPageFault = fault.toBool();
        if (i < input.queryLine.size()) {
            if (iteration.nextPage != input.queryLine.at(i)) return invalidResponse();
        } else if (iteration.nextPage != 0 || iteration.isPageFault) {
            return invalidResponse();
        }
        result.history.append(iteration);
    }
    return result;
}

QString formatPages(const QList<int> &pages)
{
    QStringList values;
    for (int page : pages) values.append(QString::number(page));
    return values.isEmpty() ? QStringLiteral("—") : values.join(QStringLiteral(", "));
}

QString localizeError(const QString &code, const QString &fallback)
{
    if (code == "ZERO_MEMORY_FRAMES") return QStringLiteral("Количество кадров должно быть больше нуля.");
    if (code == "MEMORY_LIMIT_EXCEEDED") return QStringLiteral("Превышено максимальное количество кадров (10).");
    if (code == "QUERY_LIMIT_EXCEEDED") return QStringLiteral("Допускается не более 30 запросов.");
    if (code == "EXCEEDED_MEMORY") return QStringLiteral("Начальное состояние превышает вместимость памяти.");
    if (code == "DUPLICATE_PAGES") return QStringLiteral("Начальные страницы должны быть уникальными.");
    if (code == "PAGE_OUT_OF_RANGE") return QStringLiteral("Номер страницы вне диапазона int32.");
    if (code == "ALLOCATION_ERROR") return QStringLiteral("Не удалось выделить память на сервере.");
    if (code == "INTERNAL_ERROR" || code == "NULL_POINTER") return QStringLiteral("Внутренняя ошибка сервера.");
    if (code == "REQUEST_TOO_LARGE") return QStringLiteral("Превышен допустимый размер запроса.");
    if (code == "UNSUPPORTED_MEDIA_TYPE") return QStringLiteral("Сервер не поддерживает формат запроса.");
    if (code == "BAD_REQUEST") return QStringLiteral("Сервер отклонил сетевой запрос.");
    return fallback;
}
