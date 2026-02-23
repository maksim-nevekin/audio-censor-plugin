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

#include "audio-censor-filter.h"
#include "settings-dialog.h"
#include "version.h"

#include <obs-module.h>
#include <obs-frontend-api.h>

#include <QApplication>
#include <QPointer>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace audio_censor {

namespace {

const char* kModelPath = "model_path";
const char* kBeepPath = "beep_path";
const char* kMuteAction = "mute_action";
const char* kConfidence = "confidence_threshold";
const char* kDelayMs = "delay_ms";
const char* kBannedWords = "banned_words";
const char* kCaseSensitive = "case_sensitive";

QPointer<SettingsDialog> g_settingsDialog;
WordListManager g_globalWordList;
obs_data_t* g_globalSettings = nullptr; // копия настроек из диалога для новых фильтров
std::mutex g_globalSettingsMutex;

void openSettingsDialogFromFilter(AudioCensorFilter* filter);
void onGlobalSettingsApplied(obs_data_t* data);

} // namespace

void AudioCensorFilter::pushChunkToRingBuffer(AudioChunkData chunk)
{
    uint64_t samples = static_cast<uint64_t>(chunk.frames) * static_cast<uint64_t>(chunk.channels);
    while (ringBufferTotalSamples_ + samples > static_cast<uint64_t>(maxDelaySamples_) * static_cast<uint64_t>(std::max(1, channels_))
           && !ringBuffer_.empty()) {
        AudioChunkData& front = ringBuffer_.front();
        uint64_t frontSamples = static_cast<uint64_t>(front.frames) * static_cast<uint64_t>(front.channels);
        ringBufferTotalSamples_ -= frontSamples;
        ringBuffer_.pop_front();
    }
    ringBuffer_.push_back(std::move(chunk));
    ringBufferTotalSamples_ += samples;
}

bool AudioCensorFilter::popChunkFromRingBuffer(AudioChunkData& out)
{
    if (ringBuffer_.empty())
        return false;
    out = std::move(ringBuffer_.front());
    ringBuffer_.pop_front();
    uint64_t s = static_cast<uint64_t>(out.frames) * static_cast<uint64_t>(out.channels);
    if (ringBufferTotalSamples_ >= s)
        ringBufferTotalSamples_ -= s;
    else
        ringBufferTotalSamples_ = 0;
    return true;
}

AudioCensorFilter::AudioCensorFilter(obs_source_t* source)
    : source_(source)
{
    recognizer_ = std::make_unique<SpeechRecognizer>();
    recognizer_->setWordCallback([this](const RecognizedWord& w) {
        onWordRecognized(w);
    });
    recognizer_->setRecognitionTimeoutMs(2000);

    obs_data_t* settings = obs_source_get_settings(source);
    if (settings) {
        loadSettingsFromObsData(settings);
        obs_data_release(settings);
    }

    std::lock_guard<std::mutex> lock(g_globalSettingsMutex);
    if (g_globalSettings) {
        loadSettingsFromObsData(g_globalSettings);
    }

    if (!modelPath_.empty()) {
        if (recognizer_->init(modelPath_, 16000.0f, confidenceThreshold_)) {
            blog(LOG_INFO, "[Audio Censor] Filter created, Vosk model loaded: %s", modelPath_.c_str());
        } else {
            blog(LOG_WARNING, "[Audio Censor] Filter created, but Vosk model failed to load: %s", modelPath_.c_str());
        }
    } else {
        blog(LOG_INFO, "[Audio Censor] Filter created (no model path set)");
    }
    logSettings();
}

AudioCensorFilter::~AudioCensorFilter()
{
    if (recognizer_) {
        recognizer_->shutdown();
    }
    blog(LOG_DEBUG, "[Audio Censor] Filter destroyed");
}

void AudioCensorFilter::loadSettingsFromObsData(obs_data_t* data)
{
    if (!data)
        return;

    const char* model = obs_data_get_string(data, kModelPath);
    const char* beep = obs_data_get_string(data, kBeepPath);
    if (model)
        modelPath_ = model;
    beepPath_ = (beep && *beep) ? beep : "";
    loadBeepFile(beepPath_);

    action_ = obs_data_get_bool(data, kMuteAction) ? CensorAction::Mute : CensorAction::Beep;
    confidenceThreshold_ = static_cast<float>(obs_data_get_double(data, kConfidence));
    if (confidenceThreshold_ <= 0.0f)
        confidenceThreshold_ = 0.6f;

    uint64_t delayMs = obs_data_get_int(data, kDelayMs);
    if (delayMs > 0)
        maxDelaySamples_ = static_cast<int64_t>((sampleRate_ * delayMs) / 1000);
    if (maxDelaySamples_ <= 0)
        maxDelaySamples_ = sampleRate_ / 2;

    wordList_.setCaseMode(obs_data_get_bool(data, kCaseSensitive)
                              ? WordListManager::CaseMode::CaseSensitive
                              : WordListManager::CaseMode::CaseInsensitive);

    obs_data_array_t* arr = obs_data_get_array(data, kBannedWords);
    if (arr) {
        std::vector<std::string> words;
        size_t n = obs_data_array_count(arr);
        for (size_t i = 0; i < n; ++i) {
            obs_data_t* item = obs_data_array_item(arr, i);
            const char* w = obs_data_get_string(item, "word");
            obs_data_release(item);
            if (w && w[0])
                words.push_back(w);
        }
        obs_data_array_release(arr);
        wordList_.setWords(words);
    }
}

void AudioCensorFilter::saveSettingsToObsData(obs_data_t* data) const
{
    if (!data)
        return;

    obs_data_set_string(data, kModelPath, modelPath_.c_str());
    obs_data_set_string(data, kBeepPath, beepPath_.c_str());
    obs_data_set_bool(data, kMuteAction, action_ == CensorAction::Mute);
    obs_data_set_double(data, kConfidence, static_cast<double>(confidenceThreshold_));
    obs_data_set_int(data, kDelayMs, static_cast<long long>((maxDelaySamples_ * 1000) / sampleRate_));
    obs_data_set_bool(data, kCaseSensitive,
                      wordList_.caseMode() == WordListManager::CaseMode::CaseSensitive);

    obs_data_array_t* arr = obs_data_array_create();
    for (const std::string& w : wordList_.words()) {
        obs_data_t* obj = obs_data_create();
        obs_data_set_string(obj, "word", w.c_str());
        obs_data_array_push_back(arr, obj);
        obs_data_release(obj);
    }
    obs_data_set_array(data, kBannedWords, arr);
    obs_data_array_release(arr);
}

void AudioCensorFilter::update(obs_data_t* settings)
{
    if (!settings)
        return;
    loadSettingsFromObsData(settings);

    if (!modelPath_.empty()) {
        try {
            if (!recognizer_->isInitialized() || recognizer_->init(modelPath_, 16000.0f, confidenceThreshold_)) {
                /* переинициализация при смене модели/порога */
            }
        } catch (...) {
            blog(LOG_ERROR, "[Audio Censor] Vosk init failed in update");
        }
    }
    logSettings();
}

void AudioCensorFilter::processAudio(struct obs_audio_data* audio)
{
    if (!audio || audio->frames == 0)
        return;

    sampleRate_ = 48000;
    channels_ = 0;
    for (size_t i = 0; i < MAX_AUDIO_CHANNELS; ++i) {
        if (audio->data[i])
            ++channels_;
    }
    if (channels_ == 0)
        return;

    enqueueChunk(audio);
    applyCensorEvents();

    AudioChunkData outputChunk;
    bool haveOutput = false;
    {
        std::lock_guard<std::mutex> lock(chunksMutex_);
        if (ringBufferTotalSamples_ >= static_cast<uint64_t>(maxDelaySamples_) * static_cast<uint64_t>(channels_)) {
            haveOutput = popChunkFromRingBuffer(outputChunk);
        }
    }

    if (!haveOutput) {
        for (int c = 0; c < channels_; ++c) {
            float* dst = reinterpret_cast<float*>(audio->data[c]);
            std::fill(dst, dst + audio->frames, 0.0f);
        }
        return;
    }

    if (outputChunk.channels != channels_ || outputChunk.frames != audio->frames) {
        for (int c = 0; c < channels_; ++c) {
            float* dst = reinterpret_cast<float*>(audio->data[c]);
            size_t copyFrames = std::min(static_cast<size_t>(outputChunk.frames), static_cast<size_t>(audio->frames));
            if (c < outputChunk.channels && copyFrames <= outputChunk.data[c].size()) {
                std::copy(outputChunk.data[static_cast<size_t>(c)].begin(),
                          outputChunk.data[static_cast<size_t>(c)].begin() + copyFrames,
                          dst);
                if (copyFrames < static_cast<size_t>(audio->frames))
                    std::fill(dst + copyFrames, dst + audio->frames, 0.0f);
            } else {
                std::fill(dst, dst + audio->frames, 0.0f);
            }
        }
        return;
    }

    for (int c = 0; c < channels_; ++c) {
        float* dst = reinterpret_cast<float*>(audio->data[c]);
        const auto& src = outputChunk.data[static_cast<size_t>(c)];
        std::copy(src.begin(), src.end(), dst);
    }
}

obs_properties_t* AudioCensorFilter::createProperties(void* data)
{
    obs_properties_t* props = obs_properties_create();

    obs_properties_add_path(props, kModelPath,
                            obs_module_text("Vosk model path"),
                            OBS_PATH_DIRECTORY, nullptr, nullptr);
    obs_properties_add_path(props, kBeepPath,
                            obs_module_text("Beep WAV path"),
                            OBS_PATH_FILE, "Wave files (*.wav)", nullptr);
    obs_properties_add_bool(props, kMuteAction, obs_module_text("Mute instead of beep"));
    obs_properties_add_float(props, kConfidence,
                            obs_module_text("Confidence threshold"),
                            0.0, 1.0, 0.05);
    obs_properties_add_int(props, kDelayMs,
                           obs_module_text("Delay (ms)"),
                           100, 2000, 50);
    obs_properties_add_bool(props, kCaseSensitive, obs_module_text("Case sensitive"));

    obs_property_t* btn = obs_properties_add_button(
        props, "open_settings", obs_module_text("Open Audio Censor settings"),
        [](obs_properties_t*, obs_property_t*, void* d) -> bool {
            auto* filter = static_cast<AudioCensorFilter*>(d);
            if (filter)
                filter->showSettingsDialog();
            return true;
        });
    (void)btn;

    return props;
}

void AudioCensorFilter::getDefaults(obs_data_t* settings)
{
    obs_data_set_default_bool(settings, kMuteAction, true);
    obs_data_set_default_double(settings, kConfidence, 0.6);
    obs_data_set_default_int(settings, kDelayMs, 500);
    obs_data_set_default_bool(settings, kCaseSensitive, false);
}

const char* AudioCensorFilter::getName()
{
    return obs_module_text("Audio Censor Filter");
}

void AudioCensorFilter::showSettingsDialog()
{
    openSettingsDialogFromFilter(this);
}

void AudioCensorFilter::showSettingsDialogStatic()
{
    openSettingsDialogFromFilter(nullptr);
}

void AudioCensorFilter::releaseGlobalState()
{
    std::lock_guard<std::mutex> lock(g_globalSettingsMutex);
    if (g_globalSettings) {
        obs_data_release(g_globalSettings);
        g_globalSettings = nullptr;
    }
}

void AudioCensorFilter::onWordRecognized(const RecognizedWord& word)
{
    if (!wordList_.contains(word.word))
        return;

    int64_t startSample = static_cast<int64_t>(word.start * sampleRate_);
    int64_t endSample = static_cast<int64_t>(word.end * sampleRate_);
    if (endSample <= startSample)
        return;

    {
        std::lock_guard<std::mutex> lock(censorMutex_);
        pendingIntervals_.push_back({startSample, endSample});
    }
    blog(LOG_DEBUG, "[Audio Censor] Censored word: %s", word.word.c_str());
}

void AudioCensorFilter::enqueueChunk(const struct obs_audio_data* audio)
{
    AudioChunkData chunk;
    chunk.channels = channels_;
    chunk.frames = audio->frames;
    chunk.sampleRate = sampleRate_;
    chunk.startSample = nextSampleIndex_;
    chunk.data.resize(static_cast<size_t>(channels_));

    for (int c = 0; c < channels_; ++c) {
        const float* src = reinterpret_cast<const float*>(audio->data[c]);
        chunk.data[static_cast<size_t>(c)].assign(src, src + audio->frames);
    }

    if (recognizer_ && recognizer_->isInitialized()) {
        std::vector<float> interleaved(chunk.frames * static_cast<size_t>(chunk.channels));
        for (uint32_t i = 0; i < chunk.frames; ++i) {
            for (int c = 0; c < chunk.channels; ++c) {
                interleaved[i * static_cast<size_t>(chunk.channels) + c] =
                    chunk.data[static_cast<size_t>(c)][i];
            }
        }
        recognizer_->pushAudio(interleaved.data(), chunk.frames, chunk.channels);
    }

    nextSampleIndex_ += static_cast<int64_t>(chunk.frames);

    {
        std::lock_guard<std::mutex> lock(chunksMutex_);
        pushChunkToRingBuffer(std::move(chunk));
    }
}

void AudioCensorFilter::applyCensorEvents()
{
    std::vector<CensorInterval> intervals;
    {
        std::lock_guard<std::mutex> lock(censorMutex_);
        intervals.swap(pendingIntervals_);
    }

    if (intervals.empty())
        return;

    std::lock_guard<std::mutex> lock(chunksMutex_);
    for (const CensorInterval& ci : intervals) {
        for (AudioChunkData& chunk : ringBuffer_) {
            int64_t chunkStart = chunk.startSample;
            int64_t chunkEnd = chunk.startSample + chunk.frames;

            if (ci.endSample <= chunkStart || ci.startSample >= chunkEnd)
                continue;

            int64_t from = std::max(ci.startSample, chunkStart);
            int64_t to = std::min(ci.endSample, chunkEnd);

            if (action_ == CensorAction::Mute) {
                applyMuteToChunk(chunk, from, to);
            } else {
                applyBeepToChunk(chunk, from, to);
            }
        }
    }
}

void AudioCensorFilter::applyMuteToChunk(AudioChunkData& chunk, int64_t fromSample, int64_t toSample)
{
    int64_t localFrom = fromSample - chunk.startSample;
    int64_t localTo = toSample - chunk.startSample;
    if (localFrom < 0)
        localFrom = 0;
    if (localTo > static_cast<int64_t>(chunk.frames))
        localTo = static_cast<int64_t>(chunk.frames);

    for (int c = 0; c < chunk.channels; ++c) {
        auto& ch = chunk.data[static_cast<size_t>(c)];
        for (int64_t i = localFrom; i < localTo; ++i) {
            ch[static_cast<size_t>(i)] = 0.0f;
        }
    }
}

void AudioCensorFilter::applyBeepToChunk(AudioChunkData& chunk, int64_t fromSample, int64_t toSample)
{
    if (beepSamples_.empty() || beepSampleRate_ == 0) {
        applyMuteToChunk(chunk, fromSample, toSample);
        return;
    }

    double ratio = static_cast<double>(beepSampleRate_) / static_cast<double>(chunk.sampleRate);
    int64_t localFrom = fromSample - chunk.startSample;
    int64_t localTo = toSample - chunk.startSample;
    if (localFrom < 0)
        localFrom = 0;
    if (localTo > static_cast<int64_t>(chunk.frames))
        localTo = static_cast<int64_t>(chunk.frames);

    for (int64_t i = localFrom; i < localTo; ++i) {
        double beepPos = static_cast<double>(i - localFrom) * ratio;
        size_t idx = static_cast<size_t>(std::fmod(beepPos, static_cast<double>(beepSamples_.size())));
        float s = beepSamples_[idx];
        for (int c = 0; c < chunk.channels; ++c) {
            chunk.data[static_cast<size_t>(c)][static_cast<size_t>(i)] = s;
        }
    }
}

void AudioCensorFilter::loadBeepFile(const std::string& path)
{
    beepSamples_.clear();
    beepSampleRate_ = 0;

    if (path.empty())
        return;

    std::ifstream f(path, std::ios::binary);
    if (!f) {
        blog(LOG_WARNING, "[Audio Censor] Failed to open beep WAV: %s", path.c_str());
        return;
    }

    char riff[4];
    f.read(riff, 4);
    if (std::strncmp(riff, "RIFF", 4) != 0) {
        blog(LOG_WARNING, "[Audio Censor] Invalid WAV (RIFF): %s", path.c_str());
        return;
    }

    f.seekg(22, std::ios::beg);
    uint16_t numChannels = 0;
    f.read(reinterpret_cast<char*>(&numChannels), sizeof(numChannels));
    uint32_t sampleRate = 0;
    f.read(reinterpret_cast<char*>(&sampleRate), sizeof(sampleRate));
    f.seekg(34, std::ios::beg);
    uint16_t bitsPerSample = 0;
    f.read(reinterpret_cast<char*>(&bitsPerSample), sizeof(bitsPerSample));

    f.seekg(12, std::ios::beg);
    char chunkId[4];
    uint32_t chunkSize = 0;
    while (f.read(chunkId, 4)) {
        f.read(reinterpret_cast<char*>(&chunkSize), sizeof(chunkSize));
        if (std::strncmp(chunkId, "data", 4) == 0)
            break;
        f.seekg(chunkSize, std::ios::cur);
    }

    if (std::strncmp(chunkId, "data", 4) != 0) {
        blog(LOG_WARNING, "[Audio Censor] No data chunk in WAV: %s", path.c_str());
        return;
    }

    if (bitsPerSample != 16) {
        blog(LOG_WARNING, "[Audio Censor] Only 16-bit WAV supported: %s", path.c_str());
        return;
    }

    std::vector<int16_t> pcm(chunkSize / sizeof(int16_t));
    f.read(reinterpret_cast<char*>(pcm.data()), chunkSize);

    if (numChannels == 0) {
        blog(LOG_WARNING, "[Audio Censor] Invalid WAV channels: %s", path.c_str());
        return;
    }

    size_t frames = pcm.size() / numChannels;
    beepSamples_.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        int32_t acc = 0;
        for (uint16_t c = 0; c < numChannels; ++c)
            acc += pcm[i * numChannels + c];
        beepSamples_[i] = static_cast<float>(acc) / (32767.0f * static_cast<float>(numChannels));
    }
    beepSampleRate_ = sampleRate;
    blog(LOG_INFO, "[Audio Censor] Loaded beep WAV: %s, frames=%zu, rate=%u", path.c_str(), beepSamples_.size(), beepSampleRate_);
}

void AudioCensorFilter::logSettings() const
{
    blog(LOG_INFO,
         "[Audio Censor] Settings: model='%s', confidence=%.2f, delaySamples=%lld, words=%zu",
         modelPath_.c_str(),
         static_cast<double>(confidenceThreshold_),
         static_cast<long long>(maxDelaySamples_),
         wordList_.words().size());
}

namespace {

void openSettingsDialogFromFilter(AudioCensorFilter* filter)
{
    if (!qApp)
        return;

    if (!g_settingsDialog) {
        g_settingsDialog = new SettingsDialog(&g_globalWordList);
        {
            std::lock_guard<std::mutex> lock(g_globalSettingsMutex);
            if (g_globalSettings) {
                g_settingsDialog->loadFromObsData(g_globalSettings);
            }
        }
        if (filter) {
            obs_data_t* s = obs_source_get_settings(filter->getSource());
            if (s) {
                g_settingsDialog->loadFromObsData(s);
                obs_data_release(s);
            }
        }
        QObject::connect(g_settingsDialog, &SettingsDialog::settingsApplied, []() {
            onGlobalSettingsApplied(nullptr);
        });
    } else if (filter) {
        obs_data_t* s = obs_source_get_settings(filter->getSource());
        if (s) {
            g_settingsDialog->loadFromObsData(s);
            obs_data_release(s);
        }
    }

    g_settingsDialog->show();
    g_settingsDialog->raise();
    g_settingsDialog->activateWindow();
}

void onGlobalSettingsApplied(obs_data_t* /*data*/)
{
    std::lock_guard<std::mutex> lock(g_globalSettingsMutex);
    if (g_globalSettings) {
        obs_data_release(g_globalSettings);
        g_globalSettings = nullptr;
    }
    if (g_settingsDialog) {
        g_globalSettings = obs_data_create();
        g_settingsDialog->saveToObsData(g_globalSettings);
    }
    blog(LOG_INFO, "[Audio Censor] Global settings applied");
}

} // namespace

} // namespace audio_censor
