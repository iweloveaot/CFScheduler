#ifndef SCHEDULER_GUI_DIALOGS_H
#define SCHEDULER_GUI_DIALOGS_H

#include <QDialog>
#include "cfs_scheduler.h"

class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;
class QPushButton;
class QDoubleSpinBox;

class TaskDialog : public QDialog {
    Q_OBJECT
private:
    QLineEdit* nameEdit;
    QSpinBox* niceEdit;
    QTableWidget* burstsTable;
    QPushButton* removeButton;
    QLabel* errorLabel;
    std::vector<Burst> parsedBursts;

    void appendBurst(Burst::Kind kind);

private slots:
    void addPair();
    void removePair();
    void submit();

public:
    explicit TaskDialog(QWidget* parent = nullptr);
    std::string taskName() const;
    int niceValue() const;
    const std::vector<Burst>& bursts() const;
};

class SettingsDialog : public QDialog {
    Q_OBJECT
private:
    QLineEdit* latencyEdit;
    QLineEdit* granularityEdit;
    QDoubleSpinBox* wakeupEdit;
    QLabel* errorLabel;
    SchedulerConfig parsedConfig;

private slots:
    void submit();

public:
    explicit SettingsDialog(SchedulerConfig config, QWidget* parent = nullptr);
    SchedulerConfig config() const;
};

#endif
