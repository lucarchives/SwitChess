#pragma once

#include <curl/curl.h>

#include <deque>
#include <functional>
#include <string>

struct HttpResponse {
    long status = 0;     // 0 : pas de réponse
    std::string body;
    std::string error;   // message réseau en français, vide si une réponse est arrivée
};

// GET HTTPS non bloquants, un à la fois (chess.com demande de ne pas paralléliser).
class HttpClient {
public:
    using Callback = std::function<void(const HttpResponse&)>;

    ~HttpClient();
    bool initialize();
    void get(const std::string& url, Callback callback);
    // Gros fichier : suit les redirections HTTPS et laisse plus de temps.
    void download(const std::string& url, Callback callback);
    std::size_t received() const { return body_.size(); }
    void cancelAll();
    void update();  // à appeler à chaque image
    bool busy() const { return easy_ != nullptr || !queue_.empty(); }
    void shutdown();

private:
    struct Request {
        std::string url;
        Callback callback;
        bool large = false;
    };
    void start();
    void release();
    static std::size_t write(char* data, std::size_t size, std::size_t count, void* self);

    CURLM* multi_ = nullptr;
    CURL* easy_ = nullptr;
    Request current_;
    std::string body_;
    std::deque<Request> queue_;
};
