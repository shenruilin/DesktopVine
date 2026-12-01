#pragma once

enum class Language { English, SimplifiedChinese };
inline Language language = Language::English;

inline const wchar_t* tr(const wchar_t* english, const wchar_t* chinese) {
    return language == Language::English ? english : chinese;
}

struct BilingualText {
    const wchar_t *english, *chinese;
    const wchar_t* get() const { return tr(english, chinese); }
};
