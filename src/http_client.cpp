#include "http_client.hpp"
#include "lang.hpp"

#include <utility>

namespace {
constexpr std::size_t MaxBody = 16 * 1024 * 1024, MaxDownload = 96 * 1024 * 1024;
}

HttpClient::~HttpClient() { shutdown(); }

bool HttpClient::initialize() {
    static const CURLcode global = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (global == CURLE_OK && multi_ == nullptr) multi_ = curl_multi_init();
    return multi_ != nullptr;
}

void HttpClient::get(const std::string& url, Callback callback) {
    queue_.push_back({url, std::move(callback)});
}

void HttpClient::download(const std::string& url, Callback callback) {
    queue_.push_back({url, std::move(callback), true});
}

void HttpClient::release() {
    if (easy_ == nullptr) return;
    curl_multi_remove_handle(multi_, easy_);
    curl_easy_cleanup(easy_);
    easy_ = nullptr;
}

void HttpClient::cancelAll() {
    queue_.clear();
    release();
}

void HttpClient::shutdown() {
    cancelAll();
    if (multi_ != nullptr) curl_multi_cleanup(multi_);
    multi_ = nullptr;
}

std::size_t HttpClient::write(char* data, std::size_t size, std::size_t count, void* self) {
    auto* client = static_cast<HttpClient*>(self);
    const std::size_t bytes = size * count;
    if (client->body_.size() + bytes > (client->current_.large ? MaxDownload : MaxBody)) return 0;
    client->body_.append(data, bytes);
    return bytes;
}

void HttpClient::start() {
    current_ = std::move(queue_.front());
    queue_.pop_front();
    body_.clear();
    easy_ = multi_ == nullptr ? nullptr : curl_easy_init();
    if (easy_ == nullptr) {
        const Callback callback = std::move(current_.callback);
        callback({0, {}, "Réseau indisponible"});
        return;
    }
    curl_easy_setopt(easy_, CURLOPT_URL, current_.url.c_str());
    curl_easy_setopt(easy_, CURLOPT_USERAGENT, "SwitChess/2.4 (Nintendo Switch homebrew)");
    curl_easy_setopt(easy_, CURLOPT_WRITEFUNCTION, write);
    curl_easy_setopt(easy_, CURLOPT_WRITEDATA, this);
    curl_easy_setopt(easy_, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(easy_, CURLOPT_FOLLOWLOCATION, current_.large ? 1L : 0L);
    curl_easy_setopt(easy_, CURLOPT_MAXREDIRS, 5L);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(easy_, CURLOPT_REDIR_PROTOCOLS_STR, "https");
#else
    curl_easy_setopt(easy_, CURLOPT_REDIR_PROTOCOLS, static_cast<long>(CURLPROTO_HTTPS));
#endif
    curl_easy_setopt(easy_, CURLOPT_CONNECTTIMEOUT_MS, 15000L);
    curl_easy_setopt(easy_, CURLOPT_TIMEOUT_MS, current_.large ? 1800000L : 60000L);
    if (current_.large) {  // abandonne seulement si plus rien n'arrive
        curl_easy_setopt(easy_, CURLOPT_LOW_SPEED_LIMIT, 100L);
        curl_easy_setopt(easy_, CURLOPT_LOW_SPEED_TIME, 60L);
    }
    curl_easy_setopt(easy_, CURLOPT_NOSIGNAL, 1L);
    curl_multi_add_handle(multi_, easy_);
}

void HttpClient::update() {
    if (easy_ == nullptr) {
        if (!queue_.empty()) start();
        return;
    }
    int running = 0;
    curl_multi_perform(multi_, &running);
    int remaining = 0;
    while (CURLMsg* message = curl_multi_info_read(multi_, &remaining)) {
        if (message->msg != CURLMSG_DONE) continue;
        HttpResponse response;
        if (message->data.result == CURLE_OK) {
            curl_easy_getinfo(easy_, CURLINFO_RESPONSE_CODE, &response.status);
            response.body = std::move(body_);
        } else if (message->data.result == CURLE_OPERATION_TIMEDOUT) {
            response.error = "Le serveur ne répond pas";
        } else {
            response.error = say("Connexion impossible ({0})", {curl_easy_strerror(message->data.result)});
        }
        release();
        const Callback callback = std::move(current_.callback);
        callback(response);  // peut appeler get() ou cancelAll()
        return;
    }
}
