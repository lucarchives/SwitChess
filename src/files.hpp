#pragma once

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// Écrit à côté puis renomme : une coupure ne vide pas l'ancien fichier.
inline bool replaceFile(const std::string& path, const std::string& content) {
    const std::string temporary = path + ".tmp";
    {
        std::ofstream file(temporary, std::ios::trunc | std::ios::binary);
        file << content;
        file.flush();
        if (!file) return false;
    }
    std::error_code error;
    std::filesystem::remove(path, error);  // FAT32 : rename n'écrase pas toujours
    std::filesystem::rename(temporary, path, error);
    return !error;
}

inline std::vector<std::string> splitFields(std::string line) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<std::string> fields;
    std::istringstream stream(line);
    for (std::string field; std::getline(stream, field, '\t');) fields.push_back(field);
    return fields;
}

// Un texte venu d'ailleurs ne doit pas casser la ligne où il est rangé.
inline std::string oneField(std::string text) {
    for (char& c : text) if (static_cast<unsigned char>(c) < 32) c = ' ';
    return text;
}
