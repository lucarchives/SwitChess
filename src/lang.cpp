#include "lang.hpp"

#include <SDL.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <unordered_map>

#ifdef CHESS_NX_SWITCH
#include <switch.h>
#endif

namespace {

const Language* current = nullptr;
std::unordered_map<std::string, std::string> phrases;

void load(const std::string& path) {
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        const std::size_t tab = line.find('\t');
        if (tab != std::string::npos && tab + 1 < line.size()) phrases[line.substr(0, tab)] = line.substr(tab + 1);
    }
}

std::string consoleLanguage() {
#ifdef CHESS_NX_SWITCH
    std::string code;
    if (R_SUCCEEDED(setInitialize())) {
        u64 value = 0;
        if (R_SUCCEEDED(setGetSystemLanguage(&value))) {
            char text[sizeof value + 1]{};
            std::memcpy(text, &value, sizeof value);
            code = text;
        }
        setExit();
    }
    return code;
#else
    std::string code;
    if (SDL_Locale* locales = SDL_GetPreferredLocales()) {
        if (locales[0].language != nullptr) {
            code = locales[0].language;
            if (locales[0].country != nullptr) code += std::string("-") + locales[0].country;
        }
        SDL_free(locales);
    }
    return code;
#endif
}

std::string fill(std::string text, std::initializer_list<std::string> values) {
    std::string result;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '{' && i + 2 < text.size() && text[i + 2] == '}' && text[i + 1] >= '0' &&
            static_cast<std::size_t>(text[i + 1] - '0') < values.size()) {
            result += tr(*(values.begin() + (text[i + 1] - '0')));
            i += 2;
        } else {
            result += text[i];
        }
    }
    return result;
}

}  // namespace

const std::vector<Language>& languages() {
    static const std::vector<Language> list = {
        {"en", "English", ""}, {"fr", "Français", "RDTFC"}, {"de", "Deutsch", "KDTLS"},
        {"es", "Español", "RDTAC"}, {"it", "Italiano", "RDTAC"}, {"pt", "Português", "RDTBC"},
        {"pt-BR", "Português (Brasil)", "RDTBC"}, {"nl", "Nederlands", "KDTLP"},
        {"ru", "Русский", "Кр|Ф|Л|С|К"}, {"ja", "日本語", ""}, {"ko", "한국어", ""},
        {"zh-Hans", "简体中文", ""}, {"zh-Hant", "繁體中文", ""},
    };
    return list;
}

const Language& language() { return current != nullptr ? *current : languages()[1]; }

const Language& matchLanguage(const std::string& systemCode) {
    std::string code = systemCode;
    std::replace(code.begin(), code.end(), '_', '-');
    if (code == "zh-CN" || code == "zh") code = "zh-Hans";
    if (code == "zh-TW" || code == "zh-HK" || code == "zh-MO") code = "zh-Hant";
    for (const Language& item : languages()) if (code == item.code) return item;
    // Variantes régionales : fr-CA, es-419, en-GB...
    const std::string family = code.substr(0, code.find('-'));
    for (const Language& item : languages()) if (family == item.code) return item;
    return languages().front();
}

void setLanguage(const std::string& code, const std::string& assetDirectory) {
    current = &matchLanguage(code.empty() ? consoleLanguage() : code);
    phrases.clear();
    const std::string wanted = current->code, folder = assetDirectory + "/lang/";
    if (wanted == "fr") return;
    // Le fichier brésilien ne contient que ses différences.
    if (wanted == "pt-BR") load(folder + "pt.tsv");
    load(folder + wanted + ".tsv");
}

std::string tr(const std::string& french) {
    const auto found = phrases.find(french);
    return found == phrases.end() ? french : found->second;
}

std::string say(const std::string& french, std::initializer_list<std::string> values) {
    return fill(tr(french), values);
}

std::string plural(std::size_t count, const std::string& singular, const std::string& several) {
    const std::string code = language().code;
    std::string words;
    if (code == "ru") {
        // Trois formes : 1 ход, 2 хода, 5 ходов. Les deux dernières sont séparées par « | ».
        const std::size_t ten = count % 10, hundred = count % 100;
        words = tr(several);
        const std::size_t bar = words.find('|');
        if (ten == 1 && hundred != 11) words = tr(singular);
        else if (bar != std::string::npos) {
            const bool few = ten >= 2 && ten <= 4 && (hundred < 12 || hundred > 14);
            words = few ? words.substr(0, bar) : words.substr(bar + 1);
        }
    } else {
        const bool zeroIsSingular = code == "fr" || code == "pt-BR";
        words = tr(count == 1 || (count == 0 && zeroIsSingular) ? singular : several);
    }
    const std::string number = std::to_string(count);
    // En japonais, chinois et coréen, la traduction place elle-même le nombre.
    return words.find("{0}") == std::string::npos ? number + " " + words : fill(words, {number});
}

std::string localSan(const std::string& san) {
    const std::string pieces = language().pieces;
    if (pieces.empty()) return san;
    std::vector<std::string> letters;
    if (pieces.find('|') == std::string::npos) {
        for (const char letter : pieces) letters.emplace_back(1, letter);
    } else {
        for (std::size_t from = 0; from <= pieces.size();) {
            const std::size_t to = std::min(pieces.find('|', from), pieces.size());
            letters.push_back(pieces.substr(from, to - from));
            from = to + 1;
        }
    }
    std::string output;
    for (const char symbol : san) {
        const std::size_t piece = std::string("KQRBN").find(symbol);
        if (piece == std::string::npos) output += symbol;
        else output += letters[piece];
    }
    return output;
}
