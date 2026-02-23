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

#include "word-list-manager.h"
#include <algorithm>
#include <cctype>

namespace audio_censor {

WordListManager::WordListManager() = default;

void WordListManager::setCaseMode(CaseMode mode)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (mode == caseMode_)
        return;

    std::unordered_set<std::string> newSet;
    newSet.reserve(words_.size());
    for (const auto& w : words_) {
        newSet.insert(normalize(w, mode));
    }
    words_.swap(newSet);
    caseMode_ = mode;
}

WordListManager::CaseMode WordListManager::caseMode() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return caseMode_;
}

void WordListManager::setWords(const std::vector<std::string>& list)
{
    std::lock_guard<std::mutex> lock(mutex_);
    words_.clear();
    for (const auto& w : list) {
        if (!w.empty())
            words_.insert(normalize(w, caseMode_));
    }
}

std::vector<std::string> WordListManager::words() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> out;
    out.reserve(words_.size());
    for (const auto& w : words_) {
        out.push_back(w);
    }
    return out;
}

void WordListManager::addWord(const std::string& w)
{
    if (w.empty())
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    words_.insert(normalize(w, caseMode_));
}

void WordListManager::removeWord(const std::string& w)
{
    std::lock_guard<std::mutex> lock(mutex_);
    words_.erase(normalize(w, caseMode_));
}

bool WordListManager::contains(const std::string& w) const
{
    if (w.empty())
        return false;
    std::lock_guard<std::mutex> lock(mutex_);
    return words_.find(normalize(w, caseMode_)) != words_.end();
}

std::string WordListManager::normalize(const std::string& w, CaseMode mode)
{
    if (mode == CaseMode::CaseSensitive)
        return w;

    std::string res = w;
    std::transform(res.begin(), res.end(), res.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return res;
}

} // namespace audio_censor
