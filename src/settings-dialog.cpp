/*
 * Copyright (C) 2025 Audio Censor Plugin Contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "settings-dialog.h"
#include "word-list-manager.h"

#include <obs-module.h>
#include <obs-data.h>

#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QCheckBox>
#include <QRadioButton>
#include <QLineEdit>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QFile>
#include <QTextStream>

namespace audio_censor {

namespace {

const char* kModelPath = "model_path";
const char* kBeepPath = "beep_path";
const char* kConfidence = "confidence_threshold";
const char* kMuteAction = "mute_action";
const char* kCaseSensitive = "case_sensitive";
const char* kWords = "banned_words"; // массив строк в obs_data

} // namespace

SettingsDialog::SettingsDialog(WordListManager* wordManager, QWidget* parent)
    : QDialog(parent),
      wordManager_(wordManager)
{
    setWindowTitle(QObject::tr("Audio Censor Settings"));
    resize(600, 400);

    auto* mainLayout = new QVBoxLayout(this);

    table_ = new QTableWidget(this);
    table_->setColumnCount(1);
    table_->setHorizontalHeaderLabels({QObject::tr("Forbidden word")});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);

    mainLayout->addWidget(table_);

    auto* wordButtonsLayout = new QHBoxLayout;
    addButton_ = new QPushButton(QObject::tr("Add"), this);
    removeButton_ = new QPushButton(QObject::tr("Remove"), this);
    importButton_ = new QPushButton(QObject::tr("Import..."), this);
    exportButton_ = new QPushButton(QObject::tr("Export..."), this);

    wordButtonsLayout->addWidget(addButton_);
    wordButtonsLayout->addWidget(removeButton_);
    wordButtonsLayout->addStretch();
    wordButtonsLayout->addWidget(importButton_);
    wordButtonsLayout->addWidget(exportButton_);

    mainLayout->addLayout(wordButtonsLayout);

    caseSensitiveCheckBox_ = new QCheckBox(QObject::tr("Case sensitive"), this);
    muteRadio_ = new QRadioButton(QObject::tr("Mute"), this);
    beepRadio_ = new QRadioButton(QObject::tr("Replace with beep"), this);
    muteRadio_->setChecked(true);

    auto* actionLayout = new QHBoxLayout;
    actionLayout->addWidget(caseSensitiveCheckBox_);
    actionLayout->addSpacing(20);
    actionLayout->addWidget(muteRadio_);
    actionLayout->addWidget(beepRadio_);
    actionLayout->addStretch();

    mainLayout->addLayout(actionLayout);

    auto* modelLayout = new QHBoxLayout;
    auto* modelLabel = new QLabel(QObject::tr("Vosk model path:"), this);
    modelPathEdit_ = new QLineEdit(this);
    modelBrowseButton_ = new QPushButton(QObject::tr("Browse..."), this);
    modelLayout->addWidget(modelLabel);
    modelLayout->addWidget(modelPathEdit_);
    modelLayout->addWidget(modelBrowseButton_);
    mainLayout->addLayout(modelLayout);

    auto* beepLayout = new QHBoxLayout;
    auto* beepLabel = new QLabel(QObject::tr("Beep WAV path:"), this);
    beepPathEdit_ = new QLineEdit(this);
    beepBrowseButton_ = new QPushButton(QObject::tr("Browse..."), this);
    beepLayout->addWidget(beepLabel);
    beepLayout->addWidget(beepPathEdit_);
    beepLayout->addWidget(beepBrowseButton_);
    mainLayout->addLayout(beepLayout);

    auto* confLayout = new QHBoxLayout;
    auto* confLabel = new QLabel(QObject::tr("Confidence threshold:"), this);
    confidenceSpin_ = new QDoubleSpinBox(this);
    confidenceSpin_->setRange(0.0, 1.0);
    confidenceSpin_->setDecimals(2);
    confidenceSpin_->setSingleStep(0.05);
    confidenceSpin_->setValue(0.6);
    confLayout->addWidget(confLabel);
    confLayout->addWidget(confidenceSpin_);
    confLayout->addStretch();
    mainLayout->addLayout(confLayout);

    auto* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                           Qt::Horizontal, this);
    mainLayout->addWidget(buttonBox);

    connect(addButton_, &QPushButton::clicked, this, &SettingsDialog::onAddWord);
    connect(removeButton_, &QPushButton::clicked, this, &SettingsDialog::onRemoveSelectedWord);
    connect(importButton_, &QPushButton::clicked, this, &SettingsDialog::onImportWords);
    connect(exportButton_, &QPushButton::clicked, this, &SettingsDialog::onExportWords);
    connect(modelBrowseButton_, &QPushButton::clicked, this, &SettingsDialog::onBrowseModel);
    connect(beepBrowseButton_, &QPushButton::clicked, this, &SettingsDialog::onBrowseBeep);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onAccept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    loadWordsFromManager();
}

QString SettingsDialog::modelPath() const
{
    return modelPathEdit_->text().trimmed();
}

QString SettingsDialog::beepPath() const
{
    return beepPathEdit_->text().trimmed();
}

double SettingsDialog::confidenceThreshold() const
{
    return confidenceSpin_->value();
}

bool SettingsDialog::useMuteAction() const
{
    return muteRadio_->isChecked();
}

bool SettingsDialog::isCaseSensitive() const
{
    return caseSensitiveCheckBox_->isChecked();
}

void SettingsDialog::setModelPath(const QString& path)
{
    modelPathEdit_->setText(path);
}

void SettingsDialog::setBeepPath(const QString& path)
{
    beepPathEdit_->setText(path);
}

void SettingsDialog::setConfidenceThreshold(double t)
{
    confidenceSpin_->setValue(t);
}

void SettingsDialog::setUseMuteAction(bool mute)
{
    muteRadio_->setChecked(mute);
    beepRadio_->setChecked(!mute);
}

void SettingsDialog::setCaseSensitive(bool sensitive)
{
    caseSensitiveCheckBox_->setChecked(sensitive);
}

void SettingsDialog::loadFromObsData(obs_data_t* data)
{
    if (!data)
        return;

    const char* model = obs_data_get_string(data, kModelPath);
    const char* beep = obs_data_get_string(data, kBeepPath);
    if (model)
        modelPathEdit_->setText(model);
    if (beep)
        beepPathEdit_->setText(beep);

    double conf = obs_data_get_double(data, kConfidence);
    if (conf > 0.0)
        confidenceSpin_->setValue(conf);

    bool mute = obs_data_get_bool(data, kMuteAction);
    muteRadio_->setChecked(mute);
    beepRadio_->setChecked(!mute);

    caseSensitiveCheckBox_->setChecked(obs_data_get_bool(data, kCaseSensitive));

    obs_data_array_t* arr = obs_data_get_array(data, kWords);
    if (arr) {
        table_->setRowCount(0);
        size_t n = obs_data_array_count(arr);
        for (size_t i = 0; i < n; ++i) {
            obs_data_t* item = obs_data_array_item(arr, i);
            const char* w = obs_data_get_string(item, "word");
            obs_data_release(item);
            if (w && w[0]) {
                int row = table_->rowCount();
                table_->insertRow(row);
                table_->setItem(row, 0, new QTableWidgetItem(QString::fromUtf8(w)));
            }
        }
        obs_data_array_release(arr);
    }
}

void SettingsDialog::saveToObsData(obs_data_t* data) const
{
    if (!data)
        return;

    obs_data_set_string(data, kModelPath, modelPath().toUtf8().constData());
    obs_data_set_string(data, kBeepPath, beepPath().toUtf8().constData());
    obs_data_set_double(data, kConfidence, confidenceThreshold());
    obs_data_set_bool(data, kMuteAction, useMuteAction());
    obs_data_set_bool(data, kCaseSensitive, isCaseSensitive());

    obs_data_array_t* arr = obs_data_array_create();
    for (int row = 0; row < table_->rowCount(); ++row) {
        QTableWidgetItem* item = table_->item(row, 0);
        if (!item)
            continue;
        QString w = item->text().trimmed();
        if (!w.isEmpty()) {
            obs_data_t* obj = obs_data_create();
            obs_data_set_string(obj, "word", w.toUtf8().constData());
            obs_data_array_push_back(arr, obj);
            obs_data_release(obj);
        }
    }
    obs_data_set_array(data, kWords, arr);
    obs_data_array_release(arr);
}

void SettingsDialog::onAddWord()
{
    int row = table_->rowCount();
    table_->insertRow(row);
    table_->setItem(row, 0, new QTableWidgetItem(QString()));
    table_->editItem(table_->item(row, 0));
}

void SettingsDialog::onRemoveSelectedWord()
{
    QList<QTableWidgetSelectionRange> ranges = table_->selectedRanges();
    if (ranges.isEmpty())
        return;
    int row = ranges.first().topRow();
    table_->removeRow(row);
}

void SettingsDialog::onImportWords()
{
    QString path = QFileDialog::getOpenFileName(this, QObject::tr("Import word list"), QString(),
                                                QObject::tr("Text files (*.txt);;All files (*)"));
    if (path.isEmpty())
        return;

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QObject::tr("Error"), QObject::tr("Failed to open file"));
        return;
    }

    QTextStream in(&f);
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    const QStringList lines = in.readAll().split('\n', Qt::SkipEmptyParts);
#else
    const QStringList lines = in.readAll().split('\n', QString::SkipEmptyParts);
#endif

    table_->setRowCount(0);
    for (const QString& line : lines) {
        QString w = line.trimmed();
        if (w.isEmpty() || w.startsWith(QLatin1Char('#')))
            continue;
        int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(w));
    }
}

void SettingsDialog::onExportWords()
{
    QString path = QFileDialog::getSaveFileName(this, QObject::tr("Export word list"), QString(),
                                                QObject::tr("Text files (*.txt);;All files (*)"));
    if (path.isEmpty())
        return;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QObject::tr("Error"), QObject::tr("Failed to open file for writing"));
        return;
    }

    QTextStream out(&f);
    for (int row = 0; row < table_->rowCount(); ++row) {
        QTableWidgetItem* item = table_->item(row, 0);
        if (!item)
            continue;
        QString w = item->text().trimmed();
        if (!w.isEmpty())
            out << w << '\n';
    }
}

void SettingsDialog::onBrowseModel()
{
    QString path = QFileDialog::getExistingDirectory(this, QObject::tr("Select Vosk model directory"));
    if (!path.isEmpty())
        modelPathEdit_->setText(path);
}

void SettingsDialog::onBrowseBeep()
{
    QString path = QFileDialog::getOpenFileName(this, QObject::tr("Select beep WAV file"), QString(),
                                                QObject::tr("Wave files (*.wav);;All files (*)"));
    if (!path.isEmpty())
        beepPathEdit_->setText(path);
}

void SettingsDialog::onAccept()
{
    saveWordsToManager();
    emit settingsApplied();
    accept();
}

void SettingsDialog::loadWordsFromManager()
{
    if (!wordManager_)
        return;

    std::vector<std::string> list = wordManager_->words();
    table_->setRowCount(0);
    for (const auto& w : list) {
        int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(w)));
    }
    caseSensitiveCheckBox_->setChecked(
        wordManager_->caseMode() == WordListManager::CaseMode::CaseSensitive);
}

void SettingsDialog::saveWordsToManager()
{
    if (!wordManager_)
        return;

    std::vector<std::string> list;
    for (int row = 0; row < table_->rowCount(); ++row) {
        QTableWidgetItem* item = table_->item(row, 0);
        if (!item)
            continue;
        QString w = item->text().trimmed();
        if (!w.isEmpty())
            list.emplace_back(w.toStdString());
    }
    wordManager_->setWords(list);
    wordManager_->setCaseMode(
        caseSensitiveCheckBox_->isChecked()
            ? WordListManager::CaseMode::CaseSensitive
            : WordListManager::CaseMode::CaseInsensitive);
}

} // namespace audio_censor
