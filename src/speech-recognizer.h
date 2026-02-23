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

#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <functional>
#include <vector>
#include <chrono>

struct VoskModel;
struct VoskRecognizer;

namespace audio_censor {

struct RecognizedWord {
    std::string word;
    float start = 0.0f;   // секунды
    float end = 0.0f;     // секунды
    float confidence = 0.0f;
};

/**
 * Обёртка над Vosk API для потокового распознавания речи.
 * Аудио передаётся в очередь, обрабатывается в worker-потоке.
 * Результаты отдаются через callback. Все вызовы Vosk обёрнуты в try-catch.
 */
class SpeechRecognizer {
public:
    using WordCallback = std::function<void(const RecognizedWord&)>;

    SpeechRecognizer();
    ~SpeechRecognizer();

    /** Инициализация модели и создание распознавателя. Безопасно вызывать повторно (переинициализация). */
    bool init(const std::string& modelPath, float sampleRate, float confidenceThreshold);

    void shutdown();

    /** Потокобезопасно: добавляет аудио в очередь. Если модель не загружена — данные игнорируются. */
    void pushAudio(const float* samples, size_t frames, int channels);

    void setWordCallback(WordCallback cb);

    bool isInitialized() const { return initialized_.load(std::memory_order_acquire); }

    /** Таймаут распознавания (мс). Если результат не пришёл за это время — чанк пропускается. По умолчанию 2000. */
    void setRecognitionTimeoutMs(int ms) { recognitionTimeoutMs_.store(ms); }
    int recognitionTimeoutMs() const { return recognitionTimeoutMs_.load(std::memory_order_acquire); }

private:
    struct AudioChunk {
        std::vector<float> monoSamples;
    };

    void workerThreadFunc();
    void processChunk(const AudioChunk& chunk);
    void handleResultJson(const char* jsonStr);

private:
    std::atomic<bool> running_{false};
    std::thread workerThread_;

    mutable std::mutex queueMutex_;
    std::condition_variable queueCv_;
    std::queue<AudioChunk> audioQueue_;

    mutable std::mutex cbMutex_;
    WordCallback wordCallback_;

    VoskModel* model_ = nullptr;
    VoskRecognizer* recognizer_ = nullptr;

    float sampleRate_ = 16000.0f;
    float confidenceThreshold_ = 0.6f;
    std::atomic<bool> initialized_{false};
    std::atomic<int> recognitionTimeoutMs_{2000};
};

} // namespace audio_censor
