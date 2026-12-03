#pragma once

// Loc.h — локализация интерфейса.
//
// До этого модуля в Data/ лежали готовые таблицы (StringsEnRu.json, StringsDe,
// StringsLv), но код обращался к ним НОЛЬ раз: весь UI был захардкожен
// по-русски. Англоязычный игрок видел кириллицу и не мог даже найти «Quit».
//
// Модуль намеренно не зависит от Urho3D/JSON-библиотеки:
//   * разбор плоского JSON {"key": {"ru": "...", "en": "..."}} — здесь же,
//     потому что строк на старте немного и полноценный JSON-парсер не нужен;
//   * перевод — поиск ключа с фолбэком «язык -> русский -> сам ключ».
// Всё проверяется обычным unit-тестом (tests/test_loc.cpp) без файлов.

#include <cstddef>
#include <string>
#include <vector>

namespace Loc {

enum Lang { LANG_RU = 0, LANG_EN = 1, LANG_DE = 2, LANG_LV = 3, LANG_COUNT };

inline const char* LangCode(Lang l) {
    switch (l) {
    case LANG_RU: return "ru";
    case LANG_EN: return "en";
    case LANG_DE: return "de";
    case LANG_LV: return "lv";
    default:      return "ru";
    }
}

inline const char* LangName(Lang l) {
    switch (l) {
    case LANG_RU: return "Русский";
    case LANG_EN: return "English";
    case LANG_DE: return "Deutsch";
    case LANG_LV: return "Latviešu";
    default:      return "Русский";
    }
}

// Разбор кода языка из настроек/аргументов. Всё незнакомое — русский:
// лучше показать понятный интерфейс, чем пустые строки.
inline Lang ParseLang(const std::string& code) {
    if (code == "en" || code == "EN" || code == "en-US" || code == "en-GB") return LANG_EN;
    if (code == "de" || code == "DE" || code == "de-DE") return LANG_DE;
    if (code == "lv" || code == "LV") return LANG_LV;
    return LANG_RU;
}

struct Entry {
    std::string key;
    // Переводы по индексу Lang; пустая строка = перевода нет.
    std::string text[LANG_COUNT];
};

class Catalog {
public:
    void Clear() { entries_.clear(); }

    // Добавляет запись; повторный ключ дополняет недостающие языки, но не
    // перетирает уже загруженные (позволяет собирать словарь из нескольких файлов).
    void Add(const std::string& key, Lang lang, const std::string& text) {
        if (key.empty() || text.empty()) return;
        for (Entry& e : entries_) {
            if (e.key == key) {
                if (e.text[lang].empty()) e.text[lang] = text;
                return;
            }
        }
        Entry e;
        e.key = key;
        e.text[lang] = text;
        entries_.push_back(e);
    }

    std::size_t Size() const { return entries_.size(); }

    // Перевод с фолбэком: запрошенный язык -> русский -> сам ключ.
    // Возвращаем std::string по значению, чтобы вызывающий код не держал
    // указатель на элемент вектора (он инвалидируется при Add).
    std::string Translate(const std::string& key, Lang lang) const {
        if (key.empty()) return key;
        for (const Entry& e : entries_) {
            if (e.key != key) continue;
            if (!e.text[lang].empty()) return e.text[lang];
            if (!e.text[LANG_RU].empty()) return e.text[LANG_RU];
            break;
        }
        return key;   // нет таблицы — показываем ключ, а не пустоту
    }

    // Минимальный разбор плоского JSON вида:
    //   { "quit": { "ru": "Выйти", "en": "Quit" }, ... }
    // Нужен именно плоский случай: вложенных объектов, массивов и чисел в
    // файлах строк нет. Поддерживаются \" \\ \n \t \/ и \uXXXX (кириллица
    // в файлах записана как UTF-8, но \u встречается в сторонних таблицах).
    bool LoadJson(const std::string& json) {
        std::size_t i = 0;
        if (!Expect(json, i, '{')) return false;
        while (true) {
            SkipSpace(json, i);
            if (i >= json.size()) return false;
            if (json[i] == '}') return true;
            std::string key;
            if (!ParseString(json, i, key)) return false;
            SkipSpace(json, i);
            if (!Expect(json, i, ':')) return false;
            SkipSpace(json, i);
            if (i >= json.size() || json[i] != '{') return false;
            ++i;
            while (true) {
                SkipSpace(json, i);
                if (i >= json.size()) return false;
                if (json[i] == '}') { ++i; break; }
                std::string langCode;
                std::string text;
                if (!ParseString(json, i, langCode)) return false;
                SkipSpace(json, i);
                if (!Expect(json, i, ':')) return false;
                SkipSpace(json, i);
                if (!ParseString(json, i, text)) return false;
                Add(key, ParseLang(langCode), text);
                SkipSpace(json, i);
                if (i < json.size() && json[i] == ',') { ++i; continue; }
                if (i < json.size() && json[i] == '}') { ++i; break; }
                return false;
            }
            SkipSpace(json, i);
            if (i < json.size() && json[i] == ',') { ++i; continue; }
            if (i < json.size() && json[i] == '}') return true;
            return false;
        }
    }

private:
    static void SkipSpace(const std::string& s, std::size_t& i) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    }

    static bool Expect(const std::string& s, std::size_t& i, char c) {
        SkipSpace(s, i);
        if (i >= s.size() || s[i] != c) return false;
        ++i;
        return true;
    }

    static void AppendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) { out.push_back((char)cp); }
        else if (cp < 0x800) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }

    static int HexDigit(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    static bool ParseString(const std::string& s, std::size_t& i, std::string& out) {
        SkipSpace(s, i);
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        out.clear();
        while (i < s.size()) {
            const char c = s[i++];
            if (c == '"') return true;
            if (c != '\\') { out.push_back(c); continue; }
            if (i >= s.size()) return false;
            const char esc = s[i++];
            switch (esc) {
            case '"':  out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/':  out.push_back('/'); break;
            case 'n':  out.push_back('\n'); break;
            case 't':  out.push_back('\t'); break;
            case 'r':  out.push_back('\r'); break;
            case 'b':  out.push_back('\b'); break;
            case 'f':  out.push_back('\f'); break;
            case 'u': {
                if (i + 4 > s.size()) return false;
                unsigned cp = 0;
                for (int k = 0; k < 4; ++k) {
                    const int d = HexDigit(s[i++]);
                    if (d < 0) return false;
                    cp = (cp << 4) | (unsigned)d;
                }
                // Суррогатная пара: без неё кириллица в \u-записи не соберётся.
                if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s.size() &&
                    s[i] == '\\' && s[i + 1] == 'u') {
                    unsigned lo = 0;
                    std::size_t j = i + 2;
                    bool okPair = true;
                    for (int k = 0; k < 4; ++k) {
                        const int d = HexDigit(s[j++]);
                        if (d < 0) { okPair = false; break; }
                        lo = (lo << 4) | (unsigned)d;
                    }
                    if (okPair && lo >= 0xDC00 && lo <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        i = j;
                    }
                }
                AppendUtf8(out, cp);
                break;
            }
            default: return false;
            }
        }
        return false;
    }

    std::vector<Entry> entries_;
};

} // namespace Loc
