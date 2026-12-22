#pragma once

#include <cstddef>
#include <initializer_list>
#include <string>
#include <vector>

// Langues de l'application. Le français est la langue du code : chaque phrase française sert de clé dans
// assets/lang/<code>.tsv. Gfx traduit de lui-même les textes fixes ; say() sert aux phrases composées.
struct Language {
    const char* code;
    const char* name;     // dans la langue elle-même
    const char* pieces;   // initiales de roi, dame, tour, fou et cavalier ; vide : K Q R B N
};

const std::vector<Language>& languages();
const Language& language();
// code vide : langue de la console, ou anglais si elle n'est pas proposée.
void setLanguage(const std::string& code, const std::string& assetDirectory);
const Language& matchLanguage(const std::string& systemCode);

std::string tr(const std::string& french);  // la phrase elle-même si elle n'est pas traduite
// Remplace {0}, {1}... ; les valeurs qui sont des mots connus sont traduites aussi.
std::string say(const std::string& french, std::initializer_list<std::string> values);
// « 3 coups » : accorde selon les règles de la langue.
std::string plural(std::size_t count, const std::string& singular, const std::string& several);
std::string localSan(const std::string& san);
