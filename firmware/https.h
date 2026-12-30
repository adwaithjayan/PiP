#pragma once
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <ctime>
#include <optional>
#include <string_view>
namespace pip {
// HTTPS GET only. Never follow a redirect to a different destination.
// URL query strings can be private, so keep them out of diagnostics.
class Http {
    esp_http_client_handle_t client_ = nullptr;
    size_t length_ = 0;

public:
    Http() = default;
    Http(const Http&) = delete;
    ~Http() {
        if (client_)
            esp_http_client_cleanup(client_);
    }
    bool Open(const char* url, int timeout) {
        if (!url || std::string_view(url).substr(0, 8) != "https://" || time(nullptr) < 1700000000)
            return false;
        esp_http_client_config_t cfg{};
        cfg.url = url;
        cfg.crt_bundle_attach = esp_crt_bundle_attach;
        cfg.timeout_ms = timeout;
        cfg.disable_auto_redirect = true;
        cfg.buffer_size = 4096;
        client_ = esp_http_client_init(&cfg);
        if (!client_ ||
            esp_http_client_set_header(client_, "Accept-Encoding", "identity") != ESP_OK ||
            esp_http_client_open(client_, 0) != ESP_OK)
            return false;
        auto bytes = esp_http_client_fetch_headers(client_);
        if (bytes < 0 || bytes > INT32_MAX)
            return false;
        length_ = bytes;
        return true;
    }
    int Status() const { return esp_http_client_get_status_code(client_); }
    size_t GetBodyLength() const { return length_; }
    std::optional<int> Read(char* dst, int length) {
        // Always drain cached body bytes even if the HTTP parser has reached EOF.
        int got = esp_http_client_read(client_, dst, std::min(length, 4096));
        if (got < 0 || (!got && !esp_http_client_is_complete_data_received(client_)))
            return {};
        return got;
    }
};
}  // namespace pip
