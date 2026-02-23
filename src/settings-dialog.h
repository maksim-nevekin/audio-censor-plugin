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

#pragma once

#include <QDialog>
#include <QString>
#include <vector>
#include <string>

#include <obs-data.h>

class QTableWidget;
class QPushButton;
class QCheckBox;
class QRadioButton;
class QLineEdit;
class QDoubleSpinBox;

namespace audio_censor {

class WordListManager;

/**
 * Диалог глобальных настроек (Tools -> Audio Censor).
 * Сохраняет/загружает настройки в obs_data_t для синхронизации с профилем и свойствами фильтра.
 */
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(WordListManager* wordManager, QWidget* parent = nullptr);

    QString modelPath() const;
    QString beepPath() const;
    double confidenceThreshold() const;
    bool useMuteAction() const;
    bool isCaseSensitive() const;

    void setModelPath(const QString& path);
    void setBeepPath(const QString& path);
    void setConfidenceThreshold(double t);
    void setUseMuteAction(bool mute);
    void setCaseSensitive(bool sensitive);

    /** Загрузить состояние из obs_data (например, из настроек источника). */
    void loadFromObsData(obs_data_t* data);
    /** Сохранить состояние в obs_data для привязки к источнику/профилю. */
    void saveToObsData(obs_data_t* data) const;

signals:
    void settingsApplied();

private slots:
    void onAddWord();
    void onRemoveSelectedWord();
    void onImportWords();
    void onExportWords();
    void onBrowseModel();
    void onBrowseBeep();
    void onAccept();

private:
    void loadWordsFromManager();
    void saveWordsToManager();

    WordListManager* wordManager_ = nullptr;

    QTableWidget* table_ = nullptr;
    QPushButton* addButton_ = nullptr;
    QPushButton* removeButton_ = nullptr;
    QPushButton* importButton_ = nullptr;
    QPushButton* exportButton_ = nullptr;

    QCheckBox* caseSensitiveCheckBox_ = nullptr;

    QRadioButton* muteRadio_ = nullptr;
    QRadioButton* beepRadio_ = nullptr;

    QLineEdit* modelPathEdit_ = nullptr;
    QPushButton* modelBrowseButton_ = nullptr;

    QLineEdit* beepPathEdit_ = nullptr;
    QPushButton* beepBrowseButton_ = nullptr;

    QDoubleSpinBox* confidenceSpin_ = nullptr;
};

} // namespace audio_censor
