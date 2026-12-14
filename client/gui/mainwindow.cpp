#include "mainwindow.h"
#include "settings_dialog.h"
#include "ui_mainwindow.h"
#include <QHeaderView>
#include <QAction>
#include <QPushButton>
#include <QStatusBar>
#include <QLabel>
#include <QMessageBox>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QLocale>
#include <QFont>
#include <QColor>
#include <QBrush>

namespace {
bool parsePages(const QString &text, qsizetype maxCount, QList<int> &pages, QString &error)
{
    const auto parts = text.split(QRegularExpression(QStringLiteral("[,;\\s]+")), Qt::SkipEmptyParts);
    if (parts.size() > maxCount) {
        error = QStringLiteral("Допускается не более %1 элементов.").arg(maxCount);
        return false;
    }
    static const QRegularExpression integer(QStringLiteral("^[+-]?[0-9]+$"));
    pages.clear();
    for (const auto &part : parts) {
        bool ok = false;
        const int page = part.toInt(&ok, 10);
        if (!ok || !integer.match(part).hasMatch()) {
            error = QStringLiteral("Некорректный номер страницы «%1». Требуется целое число int32.").arg(part);
            return false;
        }
        pages.append(page);
    }
    return true;
}

void prepareTable(QTableWidget *table)
{
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels({QStringLiteral("Шаг"), QStringLiteral("Запрос"),
        QStringLiteral("Состояние до запроса"), QStringLiteral("Прерывание")});
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->setSortingEnabled(false);
    auto *header = table->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::ResizeToContents);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    table->setWordWrap(true);
}

void putCell(QTableWidget *table, int row, int col, const QString &value, bool bold = false)
{
    auto *item = new QTableWidgetItem(value);
    item->setTextAlignment(col == 2 ? Qt::AlignVCenter | Qt::AlignLeft : Qt::AlignCenter);
    item->setToolTip(value);
    if (bold) {
        QFont font = item->font();
        font.setBold(true);
        item->setFont(font);
    }
    table->setItem(row, col, item);
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), config_(ConnectionConfig::load()), client_(this)
{
    ui->setupUi(this);
    prepareTable(ui->fifoTable);
    prepareTable(ui->lruTable);
    for (auto *label : {ui->fifoSummary, ui->lruSummary, ui->connectionStatus})
        label->setTextFormat(Qt::PlainText);
    ui->serverAddress->setTextFormat(Qt::PlainText);
    ui->serverAddress->setText(config_.displayAddress());

    connect(ui->settingsButton, &QPushButton::clicked, this, &MainWindow::openSettings);
    connect(ui->checkButton, &QPushButton::clicked, this, &MainWindow::checkConnection);
    connect(ui->simulateButton, &QPushButton::clicked, this, &MainWindow::startSimulation);
    connect(ui->actionSettings, &QAction::triggered, this, &MainWindow::openSettings);
    connect(ui->actionExit, &QAction::triggered, this, &QWidget::close);
    connect(ui->actionHelp, &QAction::triggered, this, [this] {
        QMessageBox::information(this, QStringLiteral("Справка"),
            QStringLiteral("Введите до 10 начальных страниц и до 30 запросов. "
                           "Разделители: пробелы, запятые или точки с запятой.\n\n"
                           "Память в каждой строке показана ДО обработки запроса. "
                           "Последняя строка — итог; она не является запросом. "
                           "FIFO показывает порядок кадров, LRU — от давно использованной "
                           "страницы к недавно использованной.\n\n"
                           "В меню «Подключение» можно изменить IP-адрес и порт сервера."));
    });
    connect(&client_, &PagingClient::healthReceived, this, [this] {
        setBusy(false);
        setConnectionStatus(QStringLiteral("Сервер доступен"));
        statusBar()->showMessage(QStringLiteral("Проверка подключения завершена."));
    });
    connect(&client_, &PagingClient::simulationReceived, this, &MainWindow::receiveSimulation);
    connect(&client_, &PagingClient::requestFailed, this, [this](const QString &message) {
        setBusy(false);
        setConnectionStatus(QStringLiteral("Ошибка запроса / проверки"));
        statusBar()->showMessage(QStringLiteral("Запрос не выполнен."));
        // Force plain text for untrusted error messages.
        QMessageBox box(QMessageBox::Warning, QStringLiteral("Ошибка взаимодействия"), message,
                        QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        box.exec();
    });
    clearResults();
    QTimer::singleShot(0, this, &MainWindow::checkConnection);
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::setBusy(bool busy)
{
    busy_ = busy;
    ui->simulateButton->setEnabled(!busy);
    ui->checkButton->setEnabled(!busy);
    ui->settingsButton->setEnabled(!busy);
    ui->actionSettings->setEnabled(!busy);
    ui->inputGroup->setEnabled(!busy);
    ui->progressBar->setVisible(busy);
}

void MainWindow::setConnectionStatus(const QString &message)
{
    ui->connectionStatus->setText(message);
}

void MainWindow::clearResults()
{
    ui->fifoTable->setRowCount(0);
    ui->lruTable->setRowCount(0);
    ui->fifoSummary->setText(QStringLiteral("Нет результатов"));
    ui->lruSummary->setText(QStringLiteral("Нет результатов"));
}

void MainWindow::openSettings()
{
    if (busy_) return;
    SettingsDialog dialog(config_, this);
    if (dialog.exec() != QDialog::Accepted) return;
    config_ = dialog.config();
    config_.save();
    ui->serverAddress->setText(config_.displayAddress());
    clearResults();
    checkConnection();
}

void MainWindow::checkConnection()
{
    if (busy_) return;
    setBusy(true);
    setConnectionStatus(QStringLiteral("Проверка подключения…"));
    statusBar()->showMessage(QStringLiteral("Отправлен GET /api/health"));
    client_.checkConnection(config_);
}

void MainWindow::startSimulation()
{
    if (busy_) return;
    SimulationInput input;
    input.memoryFrames = ui->framesSpin->value();
    QString error;
    if (!parsePages(ui->initialEdit->text(), 10, input.initialPages, error)) {
        QMessageBox::warning(this, QStringLiteral("Начальное состояние"), error.toHtmlEscaped());
        return;
    }
    if (!parsePages(ui->queryEdit->text(), 30, input.queryLine, error)) {
        QMessageBox::warning(this, QStringLiteral("Последовательность запросов"), error.toHtmlEscaped());
        return;
    }
    // The server validates initial-page uniqueness and capacity for each algorithm.
    lastInput_ = input;
    clearResults();
    setBusy(true);
    setConnectionStatus(QStringLiteral("Моделирование…"));
    statusBar()->showMessage(QStringLiteral("Отправлен POST /api/simulate"));
    client_.simulate(config_, input);
}

void MainWindow::showResult(const AlgorithmResult &result, QTableWidget *table, QLabel *summary)
{
    table->setRowCount(0);
    if (!result.ok()) {
        summary->setText(QStringLiteral("Ошибка [%1]: %2").arg(result.errorCode,
            localizeError(result.errorCode, result.errorMessage)));
        return;
    }
    const int count = static_cast<int>(result.history.size());
    table->setRowCount(count);
    int faults = 0;
    for (int i = 0; i < count; ++i) {
        const auto &step = result.history.at(i);
        const bool finalRow = i == count - 1;
        putCell(table, i, 0, finalRow ? QStringLiteral("Итог") : QString::number(i + 1), finalRow);
        putCell(table, i, 1, finalRow ? QStringLiteral("—") : QString::number(step.nextPage), finalRow);
        putCell(table, i, 2, formatPages(step.currentMemoryState), finalRow);
        putCell(table, i, 3, finalRow ? QStringLiteral("—") : (step.isPageFault ? QStringLiteral("Да") : QStringLiteral("Нет")), finalRow);
        if (!finalRow && step.isPageFault) {
            ++faults;
            table->item(i, 3)->setBackground(QBrush(QColor(255, 224, 178)));
            table->item(i, 3)->setForeground(QBrush(QColor(90, 45, 0)));
        }
    }
    table->resizeRowsToContents();
    const int requests = count - 1;
    const int hits = requests - faults;
    const QString hitRate = requests == 0 ? QStringLiteral("—")
        : QLocale().toString(100.0 * hits / requests, 'f', 1) + QStringLiteral(" %");
    summary->setText(QStringLiteral("Запросов: %1  |  Прерываний: %2  |  Попаданий: %3\nКоэффициент попаданий: %4\nИтог: %5")
        .arg(requests).arg(faults).arg(hits).arg(hitRate, formatPages(result.history.constLast().currentMemoryState)));
}

void MainWindow::receiveSimulation(const QJsonObject &response)
{
    const auto fifo = parseAlgorithmResponse(response.value("fifo"), lastInput_);
    const auto lru = parseAlgorithmResponse(response.value("lru"), lastInput_);
    showResult(fifo, ui->fifoTable, ui->fifoSummary);
    showResult(lru, ui->lruTable, ui->lruSummary);
    setBusy(false);
    setConnectionStatus(QStringLiteral("Ответ сервера получен"));
    if (fifo.ok() && lru.ok()) statusBar()->showMessage(QStringLiteral("Оба алгоритма завершены успешно."));
    else if (fifo.ok() || lru.ok()) statusBar()->showMessage(QStringLiteral("Один алгоритм завершён успешно; второй вернул ошибку."));
    else statusBar()->showMessage(QStringLiteral("Оба алгоритма вернули ошибки или некорректные данные."));
}
