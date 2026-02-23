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

#include <obs-module.h>

#include <memory>
#include <deque>
#include <mutex>
#include <vector>
#include <string>
#include <cstdint>

#include "speech-recognizer.h"
#include "word-list-manager.h"

struct obs_audio_data;

namespace audio_censor {

/** Один чанк аудио с таймкодом в сэмплах для синхронизации с результатами Vosk */
struct AudioChunkData {
    int channels = 0;
    uint32_t frames = 0;
    uint32_t sampleRate = 0;
    int64_t startSample = 0;
    std::vector<std::vector<float>> data; // [channel][frame]
};

enum class CensorAction {
    Mute = 0,
    Beep = 1
};

/** Интервал цензуры в сэмплах (startSample включительно, endSample исключительно) */
struct CensorInterval {
    int64_t startSample = 0;
    int64_t endSample = 0;
};

/**
 * Аудиофильтр OBS: цензурирование запрещённых слов в реальном времени.
 * Использует кольцевой буфер (ограниченный по объёму deque) для задержки аудио
 * и синхронизации с таймкодами распознавания. Настройки хранятся в obs_data_t
 * и могут быть переопределены для конкретного источника или подтянуты из глобального диалога.
 */
class AudioCensorFilter {
public:
    explicit AudioCensorFilter(obs_source_t* source);
    ~AudioCensorFilter();

    void update(obs_data_t* settings);
    void processAudio(struct obs_audio_data* audio);

    static obs_properties_t* createProperties(void* data);
    static void getDefaults(obs_data_t* settings);

    static const char* getId() { return "audio_censor_filter"; }
    static const char* getName();

    void showSettingsDialog();
    /** Открыть глобальное окно настроек (из меню Tools или без привязки к источнику) */
    static void showSettingsDialogStatic();
    /** Освободить глобальное состояние (вызывать из obs_module_unload) */
    static void releaseGlobalState();

    void onWordRecognized(const RecognizedWord& word);

    obs_source_t* getSource() const { return source_; }

    /** Загрузить слова и опции из obs_data (при создании/загрузке сцены) */
    void loadSettingsFromObsData(obs_data_t* data);
    /** Сохранить текущие настройки в obs_data */
    void saveSettingsToObsData(obs_data_t* data) const;

private:
    void enqueueChunk(const struct obs_audio_data* audio);
    void applyCensorEvents();
    void applyBeepToChunk(AudioChunkData& chunk, int64_t fromSample, int64_t toSample);
    void applyMuteToChunk(AudioChunkData& chunk, int64_t fromSample, int64_t toSample);

    void loadBeepFile(const std::string& path);
    void logSettings() const;

    /** Кольцевой буфер: deque с ограничением по суммарному числу сэмплов; при переполнении удаляем с головы */
    void pushChunkToRingBuffer(AudioChunkData chunk);
    bool popChunkFromRingBuffer(AudioChunkData& out);

    obs_source_t* source_ = nullptr;

    mutable std::mutex chunksMutex_;
    std::deque<AudioChunkData> ringBuffer_;
    uint64_t ringBufferTotalSamples_ = 0;
    uint32_t sampleRate_ = 48000;
    int channels_ = 2;
    int64_t nextSampleIndex_ = 0;
    int64_t maxDelaySamples_ = 48000 / 2;

    WordListManager wordList_;

    CensorAction action_ = CensorAction::Mute;
    std::string beepPath_;
    std::vector<float> beepSamples_;
    uint32_t beepSampleRate_ = 0;

    std::unique_ptr<SpeechRecognizer> recognizer_;
    std::string modelPath_;
    float confidenceThreshold_ = 0.6f;

    mutable std::mutex censorMutex_;
    std::vector<CensorInterval> pendingIntervals_;
};

} // namespace audio_censor
