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
#include <unordered_set>
#include <mutex>
#include <vector>

namespace audio_censor {

/**
 * Управление списком запрещённых слов с поддержкой учёта/игнорирования регистра.
 * Потокобезопасно.
 */
class WordListManager {
public:
    enum class CaseMode {
        CaseInsensitive,
        CaseSensitive
    };

    WordListManager();

    void setCaseMode(CaseMode mode);
    CaseMode caseMode() const;

    void setWords(const std::vector<std::string>& words);
    std::vector<std::string> words() const;

    void addWord(const std::string& w);
    void removeWord(const std::string& w);

    /** Проверка наличия слова в списке с учётом текущего режима регистра */
    bool contains(const std::string& w) const;

    /** Нормализация слова для сравнения (нижний регистр при CaseInsensitive) */
    static std::string normalize(const std::string& w, CaseMode mode);

private:
    mutable std::mutex mutex_;
    std::unordered_set<std::string> words_;
    CaseMode caseMode_ = CaseMode::CaseInsensitive;
};

} // namespace audio_censor
