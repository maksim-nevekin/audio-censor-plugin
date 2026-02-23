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

#include "speech-recognizer.h"
#include <cstring>
#include <algorithm>

#ifdef AUDIO_CENSOR_NO_VOSK
#include "vosk_stub.h"
#else
#include <vosk_api.h>
#endif

namespace audio_censor {

SpeechRecognizer::SpeechRecognizer() = default;

SpeechRecognizer::~SpeechRecognizer()
{
    shutdown();
}

bool SpeechRecognizer::init(const std::string& modelPath, float sampleRate, float confidenceThreshold)
{
    shutdown();

    if (modelPath.empty())
        return false;

    sampleRate_ = sampleRate;
    confidenceThreshold_ = confidenceThreshold;

    try {
        model_ = vosk_model_new(modelPath.c_str());
        if (!model_) {
            return false;
        }

        recognizer_ = vosk_recognizer_new(model_, static_cast<float>(sampleRate_));
        if (!recognizer_) {
            vosk_model_free(model_);
            model_ = nullptr;
            return false;
        }
    } catch (const std::exception& e) {
        if (recognizer_) {
            vosk_recognizer_free(recognizer_);
            recognizer_ = nullptr;
        }
        if (model_) {
            vosk_model_free(model_);
            model_ = nullptr;
        }
        return false;
    } catch (...) {
        if (recognizer_) {
            vosk_recognizer_free(recognizer_);
            recognizer_ = nullptr;
        }
        if (model_) {
            vosk_model_free(model_);
            model_ = nullptr;
        }
        return false;
    }

    running_ = true;
    workerThread_ = std::thread(&SpeechRecognizer::workerThreadFunc, this);
    initialized_.store(true, std::memory_order_release);

    return true;
}

void SpeechRecognizer::shutdown()
{
    initialized_.store(false, std::memory_order_release);
    running_ = false;
    queueCv_.notify_all();

    if (workerThread_.joinable()) {
        workerThread_.join();
    }

    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        while (!audioQueue_.empty())
            audioQueue_.pop();
    }

    if (recognizer_) {
        try {
            vosk_recognizer_free(recognizer_);
        } catch (...) {
            /* игнорируем при выгрузке */
        }
        recognizer_ = nullptr;
    }
    if (model_) {
        try {
            vosk_model_free(model_);
        } catch (...) {
            /* игнорируем при выгрузке */
        }
        model_ = nullptr;
    }
}

void SpeechRecognizer::pushAudio(const float* samples, size_t frames, int channels)
{
    if (!initialized_.load(std::memory_order_acquire) || !recognizer_)
        return;

    if (!samples || frames == 0 || channels <= 0)
        return;

    AudioChunk chunk;
    chunk.monoSamples.resize(frames);

    for (size_t i = 0; i < frames; ++i) {
        float acc = 0.0f;
        for (int c = 0; c < channels; ++c) {
            acc += samples[i * static_cast<size_t>(channels) + c];
        }
        chunk.monoSamples[i] = acc / static_cast<float>(channels);
    }

    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        audioQueue_.push(std::move(chunk));
    }
    queueCv_.notify_one();
}

void SpeechRecognizer::setWordCallback(WordCallback cb)
{
    std::lock_guard<std::mutex> lock(cbMutex_);
    wordCallback_ = std::move(cb);
}

void SpeechRecognizer::workerThreadFunc()
{
    while (running_) {
        AudioChunk chunk;
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            queueCv_.wait_for(lock, std::chrono::milliseconds(recognitionTimeoutMs_.load()),
                [this]() { return !running_ || !audioQueue_.empty(); });

            if (!running_)
                break;

            if (audioQueue_.empty())
                continue;

            chunk = std::move(audioQueue_.front());
            audioQueue_.pop();
        }

        processChunk(chunk);
    }
}

void SpeechRecognizer::processChunk(const AudioChunk& chunk)
{
    if (!recognizer_ || !initialized_.load(std::memory_order_acquire))
        return;

    std::vector<int16_t> pcm16(chunk.monoSamples.size());
    for (size_t i = 0; i < chunk.monoSamples.size(); ++i) {
        float s = std::clamp(chunk.monoSamples[i], -1.0f, 1.0f);
        pcm16[i] = static_cast<int16_t>(s * 32767.0f);
    }

    try {
        int accepted = vosk_recognizer_accept_waveform(recognizer_,
            reinterpret_cast<const char*>(pcm16.data()),
            static_cast<int>(pcm16.size() * sizeof(int16_t)));
        (void)accepted;

        const char* json = vosk_recognizer_result(recognizer_);
        if (json && std::strlen(json) > 0) {
            handleResultJson(json);
        }
    } catch (const std::exception&) {
        /* логирование делается снаружи через blog */
    } catch (...) {
        /* продолжаем работу без цензуры для этого чанка */
    }
}

static float extractFloatField(const std::string& json, const std::string& key, float defaultValue)
{
    std::string pattern = "\"" + key + "\":";
    auto pos = json.find(pattern);
    if (pos == std::string::npos)
        return defaultValue;

    pos += pattern.size();
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t'))
        ++pos;

    size_t end = pos;
    while (end < json.size() && (std::isdigit(static_cast<unsigned char>(json[end])) ||
                                 json[end] == '.' || json[end] == '-' || json[end] == '+'))
        ++end;

    try {
        return std::stof(json.substr(pos, end - pos));
    } catch (...) {
        return defaultValue;
    }
}

static bool extractStringField(const std::string& json, const std::string& key, std::string& out)
{
    std::string pattern = "\"" + key + "\":";
    auto pos = json.find(pattern);
    if (pos == std::string::npos)
        return false;

    pos += pattern.size();
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t'))
        ++pos;

    if (pos >= json.size() || json[pos] != '"')
        return false;

    ++pos;
    size_t end = pos;
    while (end < json.size() && json[end] != '"')
        ++end;

    if (end >= json.size())
        return false;

    out = json.substr(pos, end - pos);
    return true;
}

void SpeechRecognizer::handleResultJson(const char* jsonStr)
{
    std::string json(jsonStr);

    size_t pos = 0;
    while (true) {
        auto wordPos = json.find("\"word\":", pos);
        if (wordPos == std::string::npos)
            break;

        size_t objStart = json.rfind('{', wordPos);
        if (objStart == std::string::npos)
            break;
        size_t objEnd = json.find('}', wordPos);
        if (objEnd == std::string::npos)
            break;

        std::string obj = json.substr(objStart, objEnd - objStart + 1);

        RecognizedWord rw;
        if (!extractStringField(obj, "word", rw.word)) {
            pos = objEnd + 1;
            continue;
        }

        rw.start = extractFloatField(obj, "start", 0.0f);
        rw.end = extractFloatField(obj, "end", 0.0f);
        rw.confidence = extractFloatField(obj, "conf", 0.0f);

        if (rw.confidence >= confidenceThreshold_) {
            std::lock_guard<std::mutex> lock(cbMutex_);
            if (wordCallback_) {
                wordCallback_(rw);
            }
        }

        pos = objEnd + 1;
    }
}

} // namespace audio_censor
