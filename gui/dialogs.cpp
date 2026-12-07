#include "dialogs.h"
#include "ui_helpers.h"

#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

TaskDialog::TaskDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Создать задачу"));
    setObjectName(QStringLiteral("taskDialog"));
    resize(520, 440);
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    nameEdit = new QLineEdit(this);
    nameEdit->setObjectName(QStringLiteral("taskName"));
    nameEdit->setMaxLength(200);
    niceEdit = new QSpinBox(this);
    niceEdit->setObjectName(QStringLiteral("taskNice"));
    niceEdit->setRange(-2, 2);
    form->addRow(QStringLiteral("Имя:"), nameEdit);
    form->addRow(QStringLiteral("nice (меньше — больше вес):"), niceEdit);
    layout->addLayout(form);
    auto* hint = new QLabel(QStringLiteral(
        "Начало и конец — CPU. Кнопка добавляет пару IO → CPU.\n"
        "Длительности задаются положительным числом тактов."), this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    burstsTable = new QTableWidget(0, 2, this);
    burstsTable->setObjectName(QStringLiteral("burstsTable"));
    burstsTable->setHorizontalHeaderLabels({QStringLiteral("Тип"), QStringLiteral("Длительность")});
    burstsTable->horizontalHeader()->setStretchLastSection(true);
    burstsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(burstsTable);
    appendBurst(Burst::Kind::CPU);

    auto* row = new QHBoxLayout;
    auto* addButton = new QPushButton(QStringLiteral("Добавить IO → CPU"), this);
    addButton->setObjectName(QStringLiteral("addPair"));
    removeButton = new QPushButton(QStringLiteral("Удалить последнюю пару"), this);
    removeButton->setObjectName(QStringLiteral("removePair"));
    removeButton->setEnabled(false);
    row->addWidget(addButton);
    row->addWidget(removeButton);
    layout->addLayout(row);
    connect(addButton, &QPushButton::clicked, this, &TaskDialog::addPair);
    connect(removeButton, &QPushButton::clicked, this, &TaskDialog::removePair);

    errorLabel = new QLabel(this);
    errorLabel->setObjectName(QStringLiteral("taskError"));
    errorLabel->setStyleSheet(QStringLiteral("color: #b42318;"));
    errorLabel->setWordWrap(true);
    layout->addWidget(errorLabel);
    auto* buttons = new QDialogButtonBox(this);
    auto* create = buttons->addButton(QStringLiteral("Создать"), QDialogButtonBox::AcceptRole);
    create->setObjectName(QStringLiteral("confirmTask"));
    create->setDefault(true);
    buttons->addButton(QStringLiteral("Отмена"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &TaskDialog::submit);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void TaskDialog::appendBurst(Burst::Kind kind) {
    int row = burstsTable->rowCount();
    burstsTable->insertRow(row);
    QString text = QStringLiteral("CPU");
    if (kind == Burst::Kind::IO) {
        text = QStringLiteral("IO");
    }
    auto* item = new QTableWidgetItem(text);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    burstsTable->setItem(row, 0, item);
    auto* duration = new QLineEdit(QStringLiteral("1"), burstsTable);
    duration->setMaxLength(20);
    burstsTable->setCellWidget(row, 1, duration);
}

void TaskDialog::addPair() {
    appendBurst(Burst::Kind::IO);
    appendBurst(Burst::Kind::CPU);
    removeButton->setEnabled(true);
}

void TaskDialog::removePair() {
    if (burstsTable->rowCount() >= 3) {
        burstsTable->removeRow(burstsTable->rowCount() - 1);
        burstsTable->removeRow(burstsTable->rowCount() - 1);
    }
    removeButton->setEnabled(burstsTable->rowCount() > 1);
}

void TaskDialog::submit() {
    if (nameEdit->text().trimmed().isEmpty()) {
        errorLabel->setText(QStringLiteral("Введите имя задачи."));
        return;
    }
    std::vector<Burst> result;
    for (int row = 0; row < burstsTable->rowCount(); ++row) {
        auto* edit = qobject_cast<QLineEdit*>(burstsTable->cellWidget(row, 1));
        Tick duration = 0;
        if (!ui::parseTick(edit->text(), duration) || duration == 0) {
            errorLabel->setText(QStringLiteral("Строка %1: нужна целая положительная длительность до 2⁶⁴ − 1.").arg(row + 1));
            return;
        }
        Burst::Kind kind = Burst::Kind::CPU;
        if (row % 2 == 1) {
            kind = Burst::Kind::IO;
        }
        result.push_back({kind, duration});
    }
    parsedBursts = result;
    accept();
}

std::string TaskDialog::taskName() const { return nameEdit->text().trimmed().toUtf8().toStdString(); }
int TaskDialog::niceValue() const { return niceEdit->value(); }
const std::vector<Burst>& TaskDialog::bursts() const { return parsedBursts; }

SettingsDialog::SettingsDialog(SchedulerConfig config, QWidget* parent)
    : QDialog(parent), parsedConfig(config) {
    setWindowTitle(QStringLiteral("Настройки CFS"));
    setObjectName(QStringLiteral("settingsDialog"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    latencyEdit = new QLineEdit(ui::number(config.targetLatency), this);
    latencyEdit->setObjectName(QStringLiteral("targetLatency"));
    latencyEdit->setMaxLength(20);
    latencyEdit->setToolTip(QStringLiteral("Желаемый период, за который задачи получат CPU, в тактах."));
    granularityEdit = new QLineEdit(ui::number(config.minGranularity), this);
    granularityEdit->setObjectName(QStringLiteral("minGranularity"));
    granularityEdit->setMaxLength(20);
    granularityEdit->setToolTip(QStringLiteral("Нижняя граница бюджета CPU отдельной задачи, в тактах."));
    wakeupEdit = new QDoubleSpinBox(this);
    wakeupEdit->setObjectName(QStringLiteral("wakeupGranularity"));
    wakeupEdit->setRange(0.0, 1000000000.0);
    wakeupEdit->setDecimals(3);
    wakeupEdit->setValue(config.wakeupGranularity);
    wakeupEdit->setToolTip(QStringLiteral("Порог разницы vruntime для вытеснения при пробуждении."));
    form->addRow(QStringLiteral("targetLatency, такты:"), latencyEdit);
    form->addRow(QStringLiteral("minGranularity, такты:"), granularityEdit);
    form->addRow(QStringLiteral("wakeupGranularity:"), wakeupEdit);
    layout->addLayout(form);
    auto* hint = new QLabel(QStringLiteral("Наведите указатель на поле для пояснения.\nНастройки применяются со следующего такта."), this);
    layout->addWidget(hint);
    errorLabel = new QLabel(this);
    errorLabel->setObjectName(QStringLiteral("settingsError"));
    errorLabel->setStyleSheet(QStringLiteral("color: #b42318;"));
    errorLabel->setWordWrap(true);
    layout->addWidget(errorLabel);
    auto* buttons = new QDialogButtonBox(this);
    auto* apply = buttons->addButton(QStringLiteral("Применить"), QDialogButtonBox::AcceptRole);
    apply->setObjectName(QStringLiteral("confirmSettings"));
    buttons->addButton(QStringLiteral("Отмена"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::submit);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void SettingsDialog::submit() {
    SchedulerConfig result;
    if (!ui::parseTick(latencyEdit->text(), result.targetLatency) || result.targetLatency == 0 ||
        !ui::parseTick(granularityEdit->text(), result.minGranularity) || result.minGranularity == 0) {
        errorLabel->setText(QStringLiteral("Период и минимальный бюджет должны быть целыми положительными числами до 2⁶⁴ − 1."));
        return;
    }
    result.wakeupGranularity = wakeupEdit->value();
    parsedConfig = result;
    accept();
}

SchedulerConfig SettingsDialog::config() const { return parsedConfig; }
