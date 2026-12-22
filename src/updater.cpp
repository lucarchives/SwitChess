#include "updater.hpp"

#include "json.hpp"
#include "lang.hpp"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>

namespace {
namespace fs = std::filesystem;

constexpr const char* LatestUrl = "https://api.github.com/repos/lucarchives/SwitChess/releases/latest";
constexpr const char* DownloadPrefix = "https://github.com/lucarchives/SwitChess/releases/download/";
constexpr const char* ProgramName = "switch/switchess.nro";
constexpr std::size_t MaxProgram = 128 * 1024 * 1024;

std::uint32_t little(const std::string& data, std::size_t at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= static_cast<std::uint32_t>(static_cast<unsigned char>(data[at + i])) << (8 * i);
    return value;
}

std::string prepared(const std::string& program) { return program + ".new"; }
std::string previous(const std::string& program) { return program + ".old"; }
}  // namespace

namespace update {

const char* currentVersion() { return SWITCHESS_VERSION; }

bool newer(const std::string& candidate, const std::string& current) {
    const auto parts = [](const std::string& text) {
        std::array<int, 3> numbers{};
        std::size_t at = text.find_first_of("0123456789");
        for (int& number : numbers) {
            for (int digits = 0; at < text.size() && text[at] >= '0' && text[at] <= '9'; ++at) if (++digits <= 6) number = number * 10 + (text[at] - '0');
            if (at >= text.size() || text[at] != '.') break;
            ++at;
        }
        return numbers;
    };
    return parts(candidate) > parts(current);
}

bool extract(const std::string& zip, std::string& program, std::string& error) {
    error = "Le fichier de mise à jour est abîmé";
    program.clear();
    // Fin du répertoire central, cherchée depuis la fin : un commentaire peut la suivre.
    if (zip.size() < 22) return false;
    std::size_t end = zip.size() - 22;
    const std::size_t lowest = end > 65535 ? end - 65535 : 0;
    while (little(zip, end, 4) != 0x06054b50U) if (end-- == lowest) return false;
    std::size_t at = little(zip, end + 16, 4);
    for (std::uint32_t left = little(zip, end + 10, 2); left > 0; --left) {
        if (at > zip.size() || zip.size() - at < 46 || little(zip, at, 4) != 0x02014b50U) return false;
        const std::uint32_t method = little(zip, at + 10, 2), crc = little(zip, at + 16, 4);
        const std::size_t packed = little(zip, at + 20, 4), size = little(zip, at + 24, 4), name = little(zip, at + 28, 2);
        const std::size_t local = little(zip, at + 42, 4);
        const bool found = zip.compare(at + 46, name, ProgramName) == 0;
        at += 46 + name + little(zip, at + 30, 2) + little(zip, at + 32, 2);
        if (!found) continue;
        if (size < 0x80 || size > MaxProgram || local > zip.size() || zip.size() - local < 30 || little(zip, local, 4) != 0x04034b50U) return false;
        const std::size_t data = local + 30 + little(zip, local + 26, 2) + little(zip, local + 28, 2);
        if (data > zip.size() || packed > zip.size() - data) return false;
        if (method == 0 && packed == size) {
            program = zip.substr(data, size);
        } else if (method == 8) {
            program.resize(size);
            z_stream stream{};
            if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return false;
            stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(zip.data() + data));
            stream.avail_in = static_cast<uInt>(packed);
            stream.next_out = reinterpret_cast<Bytef*>(program.data());
            stream.avail_out = static_cast<uInt>(size);
            const int result = inflate(&stream, Z_FINISH);
            const bool whole = result == Z_STREAM_END && stream.total_out == size;
            inflateEnd(&stream);
            if (!whole) return program.clear(), false;
        }
        // Somme de contrôle du zip, puis signature d'un programme Switch.
        if (program.size() != size || crc32(0, reinterpret_cast<const Bytef*>(program.data()), static_cast<uInt>(size)) != crc ||
            program.compare(0x10, 4, "NRO0") != 0) return program.clear(), false;
        error.clear();
        return true;
    }
    return false;
}

void clean(const std::string& program) {
    std::error_code ignored;
    fs::remove(prepared(program), ignored);
    if (fs::exists(program, ignored)) fs::remove(previous(program), ignored);
}

bool apply(const std::string& program) {
    std::error_code error;
    if (program.empty() || !fs::exists(prepared(program), error)) return false;
    fs::remove(previous(program), error);
    fs::rename(program, previous(program), error);
    if (error) return false;
    fs::rename(prepared(program), program, error);
    if (error) {  // l'ancien programme reprend sa place
        fs::rename(previous(program), program, error);
        return false;
    }
    fs::remove(previous(program), error);
    return true;
}

}  // namespace update

Updater::~Updater() { shutdown(); }

void Updater::initialize(const std::string& program, bool network) {
    program_ = program;
    if (network) http_.initialize();
}

void Updater::fail(const std::string& error) {
    error_ = error;
    package_.clear();
    state_ = State::Failed;
}

void Updater::check() {
    if (busy() || state_ == State::Ready) return;
    state_ = State::Checking;
    http_.get(LatestUrl, [this](const HttpResponse& response) { checked(response); });
}

void Updater::checked(const HttpResponse& response) {
    if (response.status == 0) return fail(response.error);
    if (response.status == 403 || response.status == 429) return fail("Trop de demandes, réessayez dans une heure");
    lichess::JsonValue json;
    std::string ignored;
    if (response.status != 200 || !lichess::parseJson(response.body, json, ignored)) return fail("Réponse de GitHub illisible");
    const auto* tag = json.find("tag_name");
    const auto* assets = json.find("assets");
    version_ = tag == nullptr ? "" : tag->stringOr();
    version_.erase(0, version_.find_first_of("0123456789"));
    if (version_.empty() || version_.size() > 20) return fail("Réponse de GitHub illisible");
    if (!update::newer(version_, update::currentVersion())) {
        state_ = State::UpToDate;
        return;
    }
    url_.clear();
    for (const auto& asset : assets == nullptr ? std::vector<lichess::JsonValue>{} : assets->array) {
        const auto* name = asset.find("name");
        const auto* url = asset.find("browser_download_url");
        const auto* size = asset.find("size");
        const std::string file = name == nullptr ? "" : name->stringOr();
        const std::string address = url == nullptr ? "" : url->stringOr();
        if (file.rfind("SwitChess-", 0) != 0 || file.size() < 4 || file.compare(file.size() - 4, 4, ".zip") != 0 || address.rfind(DownloadPrefix, 0) != 0) continue;
        url_ = address;
        size_ = size == nullptr ? 0 : static_cast<std::size_t>(std::max(0, size->intOr()));
        break;
    }
    if (url_.empty()) return fail("Cette version n'a pas encore son fichier. Réessayez plus tard.");
    state_ = State::Available;
}

void Updater::download() {
    if (state_ != State::Available || !possible()) return;
    state_ = State::Downloading;
    http_.download(url_, [this](const HttpResponse& response) { downloaded(response); });
}

void Updater::downloaded(const HttpResponse& response) {
    if (response.status == 0) return fail(response.error);
    if (response.status != 200 || (size_ != 0 && response.body.size() != size_)) return fail("Téléchargement incomplet");
    package_ = response.body;
    state_ = State::Installing;
    wait_ = 2;  // le temps d'afficher « Installation »
}

void Updater::update() {
    http_.update();
    if (state_ != State::Installing || wait_-- > 0) return;
    std::string program, error;
    if (!update::extract(package_, program, error)) return fail(error);
    package_.clear();
    package_.shrink_to_fit();
    const std::string path = prepared(program_);
    bool written;
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(program.data(), static_cast<std::streamsize>(program.size()));
        file.close();
        written = !file.fail();
    }
    std::error_code code;
    if (!written || fs::file_size(path, code) != program.size() || code) {
        fs::remove(path, code);
        return fail("Écriture impossible : vérifiez la place libre sur la carte SD");
    }
    state_ = State::Ready;
}
