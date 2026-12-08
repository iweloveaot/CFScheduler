#ifndef SCHEDULER_MAIN_WINDOW_H
#define SCHEDULER_MAIN_WINDOW_H

#include <QMainWindow>
#include "simulator.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QPlainTextEdit;
class QTimer;

class MainWindow : public QMainWindow {
    Q_OBJECT
private:
    enum class RunMode { Stopped, FixedTicks, UntilDone };
    enum class TaskAction { Block, Unblock, Nice, Kill };
    struct CpuSample {
        Tick start;
        std::optional<PID> id;
    };

    Simulator simulator;
    RunMode runMode = RunMode::Stopped;
    Tick ticksLeft = 0;
    QTimer* timer;
    CpuSample history[100];
    int historySize = 0;

    QLabel* systemLabel;
    QLabel* messageLabel;
    QLabel* statsLabel;
    QPlainTextEdit* details;
    QTableWidget* tasksTable;
    QTableWidget* queueTable;
    QTableWidget* historyTable;
    QLineEdit* tickCountEdit;
    QSpinBox* speedEdit;
    QPushButton* stepButton;
    QPushButton* runFixedButton;
    QPushButton* runAllButton;
    QPushButton* pauseButton;
    QPushButton* blockButton;
    QPushButton* unblockButton;
    QPushButton* niceButton;
    QPushButton* killButton;

    void buildUi();
    void refreshViews();
    void refreshTasks();
    void refreshQueue();
    void refreshHistory();
    std::optional<PID> selectedId() const;
    void selectTask(PID id);
    bool advanceOneTick();
    bool stopIfDone();
    void stopRun(const QString& message);
    void showError(const QString& message);
    void applyTaskAction(TaskAction action);

private slots:
    void createTask();
    void changeSettings();
    void step();
    void runFixed();
    void runAll();
    void pause();
    void onTimeout();
    void changeSpeed(int milliseconds);
    void updateSelection();
    void blockSelected();
    void unblockSelected();
    void changeNiceSelected();
    void killSelected();

public:
    explicit MainWindow(QWidget* parent = nullptr);
};

#endif
