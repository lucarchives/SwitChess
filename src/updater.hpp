#pragma once

#include "http_client.hpp"

#include <string>

// Mise à jour depuis les Releases GitHub. Le programme ouvert ne peut pas se remplacer :
// le nouveau est préparé à côté, puis mis en place à la fermeture par main().
class Updater {
public:
    enum class State { Idle, Checking, UpToDate, Available, Downloading, Installing, Ready, Failed };

    ~Updater();
    // program : fichier .nro en cours d'exécution, vide si l'application ne peut pas se remplacer.
    void initialize(const std::string& program, bool network);
    void check();
    void download();
    void update();  // à appeler à chaque image
    void shutdown() { http_.shutdown(); }

    // Réponses de GitHub, publiques pour les tests.
    void checked(const HttpResponse& response);
    void downloaded(const HttpResponse& response);

    State state() const { return state_; }
    bool busy() const { return state_ == State::Checking || state_ == State::Downloading || state_ == State::Installing; }
    bool possible() const { return !program_.empty(); }
    const std::string& version() const { return version_; }  // dernière version publiée
    const std::string& error() const { return error_; }
    std::size_t size() const { return size_; }
    std::size_t received() const { return http_.received(); }

private:
    void fail(const std::string& error);

    HttpClient http_;
    State state_ = State::Idle;
    std::string program_, version_, url_, error_, package_;
    std::size_t size_ = 0;
    int wait_ = 0;
};

namespace update {
const char* currentVersion();
// « V2.10.0 » est plus récent que « 2.9 ».
bool newer(const std::string& candidate, const std::string& current);
// Sort switch/switchess.nro du zip publié et le contrôle ; false avec un message sinon.
bool extract(const std::string& zip, std::string& program, std::string& error);
// Efface les restes d'une mise à jour interrompue ; au démarrage.
void clean(const std::string& program);
// Met en place le programme préparé ; true s'il a été remplacé.
bool apply(const std::string& program);
}  // namespace update
