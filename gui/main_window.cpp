#include "main_window.h"
#include "dialogs.h"
#include "ui_helpers.h"

#include <QAbstractItemView>
#include <QColor>
#include <QFont>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <exception>
#include <limits>

namespace {
    QString taskName(const Task& task) {
        return QString::fromUtf8(task.taskName().c_str());
    }

    void prepareTable(QTableWidget* table) {
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setAlternatingRowColors(true);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    }

    void setCell(QTableWidget* table, int row, int column, const QString& text) {
        table->setItem(row, column, new QTableWidgetItem(text));
    }
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("CFS — симулятор планировщика"));
    resize(1200, 800);
    setMinimumSize(900, 650);
    timer = new QTimer(this);
    timer->setInterval(200);
    connect(timer, &QTimer::timeout, this, &MainWindow::onTimeout);
    buildUi();
    refreshViews();
}

void MainWindow::buildUi() {
    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* layout = new QVBoxLayout(central);
    systemLabel = new QLabel(this);
    systemLabel->setObjectName(QStringLiteral("systemState"));
    systemLabel->setTextFormat(Qt::PlainText);
    systemLabel->setWordWrap(true);
    systemLabel->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: bold; padding: 10px;"));
    layout->addWidget(systemLabel);

    auto* controls = new QHBoxLayout;
    stepButton = new QPushButton(QStringLiteral("Один такт"), this);
    stepButton->setObjectName(QStringLiteral("stepButton"));
    tickCountEdit = new QLineEdit(QStringLiteral("10"), this);
    tickCountEdit->setObjectName(QStringLiteral("tickCount"));
    tickCountEdit->setMaxLength(20);
    tickCountEdit->setMaximumWidth(150);
    runFixedButton = new QPushButton(QStringLiteral("Выполнить N"), this);
    runFixedButton->setObjectName(QStringLiteral("runFixedButton"));
    runAllButton = new QPushButton(QStringLiteral("До завершения"), this);
    runAllButton->setObjectName(QStringLiteral("runAllButton"));
    pauseButton = new QPushButton(QStringLiteral("Пауза"), this);
    pauseButton->setObjectName(QStringLiteral("pauseButton"));
    speedEdit = new QSpinBox(this);
    speedEdit->setObjectName(QStringLiteral("speed"));
    speedEdit->setRange(1, 2000);
    speedEdit->setValue(200);
    speedEdit->setSuffix(QStringLiteral(" мс/такт"));
    controls->addWidget(stepButton);
    controls->addSpacing(10);
    controls->addWidget(tickCountEdit);
    controls->addWidget(runFixedButton);
    controls->addWidget(runAllButton);
    controls->addWidget(pauseButton);
    controls->addStretch();
    controls->addWidget(new QLabel(QStringLiteral("Задержка:"), this));
    controls->addWidget(speedEdit);
    layout->addLayout(controls);
    connect(stepButton, &QPushButton::clicked, this, &MainWindow::step);
    connect(runFixedButton, &QPushButton::clicked, this, &MainWindow::runFixed);
    connect(runAllButton, &QPushButton::clicked, this, &MainWindow::runAll);
    connect(pauseButton, &QPushButton::clicked, this, &MainWindow::pause);
    connect(speedEdit, &QSpinBox::valueChanged, this, &MainWindow::changeSpeed);

    auto* actions = new QHBoxLayout;
    auto* create = new QPushButton(QStringLiteral("Создать задачу"), this);
    create->setObjectName(QStringLiteral("createButton"));
    blockButton = new QPushButton(QStringLiteral("Заблокировать"), this);
    blockButton->setObjectName(QStringLiteral("blockButton"));
    unblockButton = new QPushButton(QStringLiteral("Разблокировать"), this);
    unblockButton->setObjectName(QStringLiteral("unblockButton"));
    niceButton = new QPushButton(QStringLiteral("Изменить nice"), this);
    niceButton->setObjectName(QStringLiteral("niceButton"));
    killButton = new QPushButton(QStringLiteral("Завершить задачу"), this);
    killButton->setObjectName(QStringLiteral("killButton"));
    auto* settings = new QPushButton(QStringLiteral("Настройки CFS"), this);
    settings->setObjectName(QStringLiteral("settingsButton"));
    actions->addWidget(create);
    actions->addWidget(blockButton);
    actions->addWidget(unblockButton);
    actions->addWidget(niceButton);
    actions->addWidget(killButton);
    actions->addStretch();
    actions->addWidget(settings);
    layout->addLayout(actions);
    connect(create, &QPushButton::clicked, this, &MainWindow::createTask);
    connect(settings, &QPushButton::clicked, this, &MainWindow::changeSettings);
    connect(blockButton, &QPushButton::clicked, this, &MainWindow::blockSelected);
    connect(unblockButton, &QPushButton::clicked, this, &MainWindow::unblockSelected);
    connect(niceButton, &QPushButton::clicked, this, &MainWindow::changeNiceSelected);
    connect(killButton, &QPushButton::clicked, this, &MainWindow::killSelected);

    auto* splitter = new QSplitter(Qt::Vertical, this);
    tasksTable = new QTableWidget(0, 9, splitter);
    tasksTable->setObjectName(QStringLiteral("tasksTable"));
    tasksTable->setHorizontalHeaderLabels({QStringLiteral("PID"), QStringLiteral("Имя"),
        QStringLiteral("Состояние"), QStringLiteral("nice"), QStringLiteral("Вес"),
        QStringLiteral("vruntime"), QStringLiteral("CPU time"), QStringLiteral("Burst"),
        QStringLiteral("Остаток")});
    prepareTable(tasksTable);
    tasksTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    connect(tasksTable, &QTableWidget::itemSelectionChanged, this, &MainWindow::updateSelection);

    auto* tabs = new QTabWidget(splitter);
    details = new QPlainTextEdit(tabs);
    details->setObjectName(QStringLiteral("taskDetails"));
    details->setReadOnly(true);
    tabs->addTab(details, QStringLiteral("Подробности задачи"));
    queueTable = new QTableWidget(0, 5, tabs);
    queueTable->setObjectName(QStringLiteral("queueTable"));
    queueTable->setHorizontalHeaderLabels({QStringLiteral("Порядок"), QStringLiteral("PID"),
        QStringLiteral("Имя"), QStringLiteral("vruntime"), QStringLiteral("Вес")});
    prepareTable(queueTable);
    queueTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tabs->addTab(queueTable, QStringLiteral("Очередь READY"));
    statsLabel = new QLabel(tabs);
    statsLabel->setObjectName(QStringLiteral("statsLabel"));
    statsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statsLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    statsLabel->setMargin(12);
    tabs->addTab(statsLabel, QStringLiteral("Статистика"));
    historyTable = new QTableWidget(1, 0, tabs);
    historyTable->setObjectName(QStringLiteral("historyTable"));
    historyTable->setVerticalHeaderLabels({QStringLiteral("CPU")});
    historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    historyTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    historyTable->setToolTip(QStringLiteral("Последние 100 интервалов. Цветная ячейка — выполнявшийся PID; серая — простой."));
    tabs->addTab(historyTable, QStringLiteral("История CPU (100 тактов)"));
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    layout->addWidget(splitter, 1);

    auto* hint = new QLabel(QStringLiteral(
        "CPU показывает назначение на следующий интервал. Новая задача начнёт работу после первого назначения. "
        "Открытие диалога или ручная команда ставят автозапуск на паузу."), this);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    messageLabel = new QLabel(QStringLiteral("Создайте задачу, затем выполните один такт или запустите симуляцию."), this);
    messageLabel->setObjectName(QStringLiteral("messageLabel"));
    messageLabel->setTextFormat(Qt::PlainText);
    messageLabel->setWordWrap(true);
    layout->addWidget(messageLabel);
}

std::optional<PID> MainWindow::selectedId() const {
    int row = tasksTable->currentRow();
    if (row < 0 || tasksTable->item(row, 0) == nullptr) {
        return std::nullopt;
    }
    return static_cast<PID>(tasksTable->item(row, 0)->data(Qt::UserRole).toULongLong());
}

void MainWindow::selectTask(PID id) {
    for (int row = 0; row < tasksTable->rowCount(); ++row) {
        if (tasksTable->item(row, 0)->data(Qt::UserRole).toULongLong() == id) {
            tasksTable->selectRow(row);
            return;
        }
    }
}

void MainWindow::refreshTasks() {
    std::optional<PID> selection = selectedId();
    QSignalBlocker blocker(tasksTable);
    tasksTable->setRowCount(static_cast<int>(simulator.tasks().GetSize()));
    int row = 0;
    for (const Task& task : simulator.tasks()) {
        setCell(tasksTable, row, 0, ui::number(task.id()));
        tasksTable->item(row, 0)->setData(Qt::UserRole, static_cast<qulonglong>(task.id()));
        setCell(tasksTable, row, 1, taskName(task));
        QString state = ui::stateName(task.currentState());
        if (task.currentState() == Task::State::BLOCKED) {
            if (task.ioWakeTick().has_value()) {
                state += QStringLiteral(" (IO)");
            } else {
                state += QStringLiteral(" (ручная)");
            }
        }
        setCell(tasksTable, row, 2, state);
        setCell(tasksTable, row, 3, QString::number(task.niceValue()));
        setCell(tasksTable, row, 4, ui::number(task.scheduling().weight));
        setCell(tasksTable, row, 5, QString::number(task.scheduling().vruntime, 'g', 12));
        setCell(tasksTable, row, 6, ui::number(task.scheduling().sumExecRuntime));
        QString kind = QStringLiteral("CPU");
        Tick remaining = task.remainingCpuTime();
        if (task.burstList().Get(static_cast<int>(task.currentBurstIndex())).kind == Burst::Kind::IO) {
            kind = QStringLiteral("IO");
            remaining = task.remainingIoTime(simulator.now());
        }
        setCell(tasksTable, row, 7, kind + QStringLiteral(" #") + ui::number(task.currentBurstIndex() + 1));
        QString rest = ui::number(remaining);
        if (task.currentState() == Task::State::TERMINATED) {
            rest = QStringLiteral("—");
        }
        setCell(tasksTable, row, 8, rest);
        if (task.currentState() == Task::State::RUNNING) {
            for (int column = 0; column < tasksTable->columnCount(); ++column) {
                tasksTable->item(row, column)->setBackground(QColor(218, 241, 229));
            }
        }
        ++row;
    }
    if (selection.has_value()) {
        selectTask(*selection);
    }
}

void MainWindow::refreshQueue() {
    DynamicArray<SchedulingKey> keys = simulator.readyQueue().orderedKeys();
    queueTable->setRowCount(static_cast<int>(keys.GetSize()));
    int row = 0;
    for (const SchedulingKey& key : keys) {
        const Task& task = *simulator.findTask(key.id);
        setCell(queueTable, row, 0, QString::number(row + 1));
        setCell(queueTable, row, 1, ui::number(key.id));
        setCell(queueTable, row, 2, taskName(task));
        setCell(queueTable, row, 3, QString::number(key.vruntime, 'g', 12));
        setCell(queueTable, row, 4, ui::number(task.scheduling().weight));
        if (row == 0) {
            for (int column = 0; column < queueTable->columnCount(); ++column) {
                queueTable->item(row, column)->setBackground(QColor(224, 235, 253));
            }
        }
        ++row;
    }
}

void MainWindow::refreshHistory() {
    historyTable->setColumnCount(historySize);
    int column = 0;
    for (int i = 0; i < historySize; ++i) {
        const CpuSample& sample = history[i];
        historyTable->setHorizontalHeaderItem(column,
            new QTableWidgetItem(QStringLiteral("[%1, %2)").arg(ui::number(sample.start), ui::number(sample.start + 1))));
        QString label = QStringLiteral("IDLE");
        QColor color(231, 234, 239);
        if (sample.id.has_value()) {
            label = QStringLiteral("PID ") + ui::number(*sample.id);
            color = QColor::fromHsv(static_cast<int>(*sample.id % 12) * 30, 75, 245);
        }
        setCell(historyTable, 0, column, label);
        historyTable->item(0, column)->setBackground(color);
        historyTable->item(0, column)->setForeground(QColor(25, 30, 40));
        ++column;
    }
    if (historySize > 0) {
        historyTable->scrollToItem(historyTable->item(0, historySize - 1));
    }
}

void MainWindow::refreshViews() {
    QString cpuText = QStringLiteral("IDLE");
    if (simulator.currentTaskId().has_value()) {
        const Task& task = *simulator.findTask(*simulator.currentTaskId());
        cpuText = QStringLiteral("PID %1 (%2)").arg(ui::number(task.id()), taskName(task));
    }
    systemLabel->setText(QStringLiteral("Время: %1    |    CPU: %2    |    minVruntime: %3")
        .arg(ui::number(simulator.now()), cpuText, QString::number(simulator.minVruntime(), 'g', 12)));
    refreshTasks();
    refreshQueue();
    refreshHistory();
    SimulatorStats stats = simulator.stats();
    statsLabel->setText(QStringLiteral(
        "Всего тактов: %1    |    Занятых: %2    |    Загрузка CPU: %3%\n"
        "Переключения контекста: %4\n\n"
        "Создано: %5    |    READY: %6    |    RUNNING: %7    |    BLOCKED: %8\n"
        "Завершились сами: %9    |    Сняты пользователем: %10\n\n"
        "Среднее ожидание (все задачи): %11\n"
        "Средний отклик (получившие CPU): %12\n"
        "Среднее turnaround (завершившиеся сами): %13")
        .arg(ui::number(stats.totalTicks)).arg(ui::number(stats.busyTicks))
        .arg(QString::number(stats.cpuUtilization, 'f', 1)).arg(ui::number(stats.contextSwitches))
        .arg(ui::number(stats.createdTasks)).arg(ui::number(stats.readyTasks))
        .arg(ui::number(stats.runningTasks)).arg(ui::number(stats.blockedTasks))
        .arg(ui::number(stats.completedTasks)).arg(ui::number(stats.killedTasks))
        .arg(QString::number(stats.averageWaitingTime, 'f', 2))
        .arg(QString::number(stats.averageResponseTime, 'f', 2))
        .arg(QString::number(stats.averageTurnaroundTime, 'f', 2)));
    bool running = runMode != RunMode::Stopped;
    stepButton->setEnabled(!running);
    runFixedButton->setEnabled(!running);
    runAllButton->setEnabled(!running);
    tickCountEdit->setEnabled(!running);
    pauseButton->setEnabled(running);
    updateSelection();
}

void MainWindow::updateSelection() {
    std::optional<PID> id = selectedId();
    const Task* task = nullptr;
    if (id.has_value()) {
        task = simulator.findTask(*id);
    }
    bool active = task != nullptr && task->currentState() != Task::State::TERMINATED;
    blockButton->setEnabled(active && (task->currentState() == Task::State::READY ||
                                       task->currentState() == Task::State::RUNNING));
    unblockButton->setEnabled(active && task->currentState() == Task::State::BLOCKED &&
                              !task->ioWakeTick().has_value());
    niceButton->setEnabled(active);
    killButton->setEnabled(active);
    if (task == nullptr) {
        details->setPlainText(QStringLiteral("Выберите задачу в таблице."));
        return;
    }
    const TaskStats& stats = task->statistics();
    QString reason = QStringLiteral("—");
    if (stats.reason == TaskStats::Reason::Completed) {
        reason = QStringLiteral("Completed — выполнена");
    } else if (stats.reason == TaskStats::Reason::Killed) {
        reason = QStringLiteral("Killed — снята пользователем");
    }
    QString response = QStringLiteral("—");
    QString turnaround = QStringLiteral("—");
    if (stats.firstRuntime.has_value()) {
        response = ui::number(*stats.firstRuntime - stats.startTime);
    }
    if (stats.reason == TaskStats::Reason::Completed && stats.terminateTime.has_value()) {
        turnaround = ui::number(*stats.terminateTime - stats.startTime);
    }
    details->setPlainText(QStringLiteral(
        "PID %1 — %2\n%3\nНагрузка: %4\n"
        "Создание: %5 | Первое назначение: %6 | Завершение: %7\n"
        "Ожидание: %8 | Отклик: %9 | Turnaround: %10\n"
        "Причина завершения: %11 | Срок IO: %12")
        .arg(ui::number(task->id())).arg(taskName(*task)).arg(ui::stateName(task->currentState()))
        .arg(ui::burstDescription(*task)).arg(ui::number(stats.startTime))
        .arg(ui::optionalTime(stats.firstRuntime)).arg(ui::optionalTime(stats.terminateTime))
        .arg(ui::number(stats.timeInReadiness)).arg(response).arg(turnaround)
        .arg(reason).arg(ui::optionalTime(task->ioWakeTick())));
}

void MainWindow::showError(const QString& message) {
    messageLabel->setStyleSheet(QStringLiteral("color: #b42318; font-weight: bold;"));
    messageLabel->setText(QStringLiteral("Ошибка: ") + message);
}

void MainWindow::stopRun(const QString& message) {
    timer->stop();
    runMode = RunMode::Stopped;
    ticksLeft = 0;
    messageLabel->setStyleSheet(QString());
    messageLabel->setText(message);
    refreshViews();
}

void MainWindow::createTask() {
    stopRun(QStringLiteral("Автозапуск приостановлен для создания задачи."));
    TaskDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    try {
        DynamicArray<Burst> bursts;
        for (const Burst& burst : dialog.bursts()) {
            bursts.Append(burst);
        }
        PID id = simulator.createTask(dialog.taskName(), dialog.niceValue(), bursts);
        refreshViews();
        selectTask(id);
        messageLabel->setText(QStringLiteral("Создана задача PID ") + ui::number(id));
    } catch (const std::exception& error) {
        showError(QString::fromUtf8(error.what()));
    }
}

void MainWindow::changeSettings() {
    stopRun(QStringLiteral("Автозапуск приостановлен для изменения настроек."));
    SettingsDialog dialog(simulator.config(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    try {
        simulator.setConfig(dialog.config());
        messageLabel->setText(QStringLiteral("Настройки CFS применены."));
        refreshViews();
    } catch (const std::exception& error) {
        showError(QString::fromUtf8(error.what()));
    }
}

bool MainWindow::advanceOneTick() {
    CpuSample sample{simulator.now(), simulator.currentTaskId()};
    try {
        simulator.tick();
    } catch (const std::exception& error) {
        stopRun(QStringLiteral("Симуляция остановлена."));
        showError(QString::fromUtf8(error.what()));
        return false;
    }
    if (historySize == 100) {
        for (int i = 1; i < historySize; ++i) {
            history[i - 1] = history[i];
        }
        --historySize;
    }
    history[historySize] = sample;
    ++historySize;
    refreshViews();
    return true;
}

void MainWindow::step() {
    if (runMode != RunMode::Stopped) {
        return;
    }
    if (advanceOneTick()) {
        messageLabel->setStyleSheet(QString());
        messageLabel->setText(QStringLiteral("Выполнен один такт."));
    }
}

void MainWindow::runFixed() {
    if (runMode != RunMode::Stopped) {
        return;
    }
    Tick count = 0;
    if (!ui::parseTick(tickCountEdit->text(), count)) {
        showError(QStringLiteral("Введите целое количество тактов от 0 до 2⁶⁴ − 1."));
        return;
    }
    if (count > std::numeric_limits<Tick>::max() - simulator.now()) {
        showError(QStringLiteral("Количество тактов приведёт к переполнению времени."));
        return;
    }
    if (count == 0) {
        stopRun(QStringLiteral("Запрошено 0 тактов: состояние сохранено."));
        return;
    }
    ticksLeft = count;
    runMode = RunMode::FixedTicks;
    messageLabel->setStyleSheet(QString());
    messageLabel->setText(QStringLiteral("Автозапуск: осталось тактов ") + ui::number(ticksLeft));
    timer->start();
    refreshViews();
}

bool MainWindow::stopIfDone() {
    bool unfinished = false;
    bool canProgress = false;
    for (const Task& task : simulator.tasks()) {
        if (task.currentState() != Task::State::TERMINATED) {
            unfinished = true;
            if (task.currentState() == Task::State::READY ||
                task.currentState() == Task::State::RUNNING || task.ioWakeTick().has_value()) {
                canProgress = true;
            }
        }
    }
    if (!unfinished) {
        stopRun(QStringLiteral("Все задачи завершены."));
        return true;
    }
    if (!canProgress) {
        stopRun(QStringLiteral("Остались только вручную заблокированные задачи. Разблокируйте задачу для продолжения."));
        return true;
    }
    return false;
}

void MainWindow::runAll() {
    if (runMode != RunMode::Stopped || stopIfDone()) {
        return;
    }
    runMode = RunMode::UntilDone;
    messageLabel->setStyleSheet(QString());
    messageLabel->setText(QStringLiteral("Выполнение до завершения. Можно нажать «Пауза»."));
    timer->start();
    refreshViews();
}

void MainWindow::pause() {
    stopRun(QStringLiteral("Пауза. Продолжайте пошагово или запустите выполнение снова."));
}

void MainWindow::onTimeout() {
    if (runMode == RunMode::Stopped) {
        return;
    }
    if (runMode == RunMode::UntilDone && stopIfDone()) {
        return;
    }
    if (!advanceOneTick()) {
        return;
    }
    if (runMode == RunMode::FixedTicks) {
        --ticksLeft;
        if (ticksLeft == 0) {
            stopRun(QStringLiteral("Выполнено запрошенное количество тактов."));
        } else {
            messageLabel->setText(QStringLiteral("Автозапуск: осталось тактов ") + ui::number(ticksLeft));
        }
    } else {
        stopIfDone();
    }
}

void MainWindow::changeSpeed(int milliseconds) {
    timer->setInterval(milliseconds);
}

void MainWindow::applyTaskAction(TaskAction action) {
    std::optional<PID> id = selectedId();
    if (!id.has_value()) {
        return;
    }
    stopRun(QStringLiteral("Автозапуск приостановлен для ручной команды."));
    try {
        switch (action) {
            case TaskAction::Block: simulator.blockTask(*id); break;
            case TaskAction::Unblock: simulator.unblockTask(*id); break;
            case TaskAction::Kill: simulator.killTask(*id); break;
            case TaskAction::Nice: {
                bool accepted = false;
                int nice = QInputDialog::getInt(this, QStringLiteral("Изменить nice"),
                    QStringLiteral("nice (от −2 до 2):"), simulator.findTask(*id)->niceValue(),
                    -2, 2, 1, &accepted);
                if (!accepted) {
                    return;
                }
                simulator.setNice(*id, nice);
                break;
            }
        }
        refreshViews();
        messageLabel->setText(QStringLiteral("Команда выполнена для PID ") + ui::number(*id));
    } catch (const std::exception& error) {
        showError(QString::fromUtf8(error.what()));
    }
}

void MainWindow::blockSelected() { applyTaskAction(TaskAction::Block); }
void MainWindow::unblockSelected() { applyTaskAction(TaskAction::Unblock); }
void MainWindow::changeNiceSelected() { applyTaskAction(TaskAction::Nice); }
void MainWindow::killSelected() { applyTaskAction(TaskAction::Kill); }
