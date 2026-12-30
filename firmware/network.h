#pragma once
#include <esp_event.h>
#include <esp_http_server.h>
#include <esp_netif_sntp.h>
#include <esp_wifi.h>
#include "usb.h"

namespace pip {
extern const char portal[] asm("_binary_wifi_configuration_html_start");
class Network {
    std::atomic<bool> connected_{false}, retry_{false};
    bool station_ = false, clockStarted_ = false;
    int64_t next_ = 0, sync_retry_ = 0;
    static void Link(void* context, esp_event_base_t base, int32_t id, void*) {
        auto& self = *static_cast<Network*>(context);
        if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
            self.retry_ = false;
            self.connected_ = true;
        } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
            self.connected_ = false;
            self.retry_ = true;
        }
    }
    static esp_err_t Request(httpd_req_t* req) {
        char header[24];
        if (httpd_req_get_hdr_value_str(req, "Host", header, sizeof(header)) != ESP_OK ||
            (strcmp(header, "192.168.4.1") && strcmp(header, "192.168.4.1:80")))
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Use 192.168.4.1");
        httpd_resp_set_hdr(req, "Cache-Control", "no-store");
        httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
        if (req->method == HTTP_GET)
            return httpd_resp_sendstr(req, portal);
        char in[1024]{}, out[2048]{};
        if (!req->content_len || req->content_len >= sizeof(in) ||
            httpd_req_get_hdr_value_str(req, "X-PiP", header, sizeof(header)) != ESP_OK ||
            strcmp(header, "settings"))
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad request");
        size_t n = 0;
        while (n < req->content_len) {
            int got = httpd_req_recv(req, in + n, req->content_len - n);
            if (got <= 0)
                return ESP_FAIL;
            n += got;
        }
        if (memchr(in, 0, n) || !static_cast<Usb*>(req->user_ctx)->Mobile(in, out, sizeof(out)))
            return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid settings");
        httpd_resp_set_type(req, "application/json");
        return httpd_resp_sendstr(req, out);
    }
    bool Hotspot(Usb& usb) {
        if (!esp_netif_create_default_wifi_ap())
            return false;
        wifi_config_t cfg{};
        snprintf(name, sizeof(name), "PiP-%04X", unsigned(esp_random() & 0xffff));
        snprintf(password, sizeof(password), "%08X%04X", unsigned(esp_random()),
                 unsigned(esp_random() & 0xffff));
        strcpy((char*)cfg.ap.ssid, name);
        strcpy((char*)cfg.ap.password, password);
        cfg.ap.max_connection = 1;
        cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;
        if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK ||
            esp_wifi_set_config(WIFI_IF_AP, &cfg) != ESP_OK || esp_wifi_start() != ESP_OK)
            return false;
        httpd_handle_t server = nullptr;
        httpd_config_t options = HTTPD_DEFAULT_CONFIG();
        options.stack_size = 12288;
        if (httpd_start(&server, &options) != ESP_OK)
            return false;
        httpd_uri_t endpoint{};
        endpoint.uri = "/";
        endpoint.method = HTTP_GET;
        endpoint.handler = Request;
        endpoint.user_ctx = &usb;
        if (httpd_register_uri_handler(server, &endpoint) != ESP_OK)
            return false;
        endpoint.uri = "/pip";
        endpoint.method = HTTP_POST;
        return httpd_register_uri_handler(server, &endpoint) == ESP_OK;
    }

public:
    char name[12]{}, password[13]{};
    bool setup = false;
    bool Begin(Usb& usb, bool disable) {
        NetworkChoice wifi{};
        bool open = GetSetting("setup2", 0);
        if (open && !SetSetting("setup2", 0, true))
            return false;
        if (disable) {
            return SetSetting("net2", 0, true);
        }
        if (!open && (!GetSetting("net2", 0) || !HasNetwork(&wifi)))
            return true;
        if (esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK)
            return false;
        wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
        if (esp_wifi_init(&init) != ESP_OK || esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK)
            return false;
        if (open) {
            setup = Hotspot(usb);
            if (!setup)
                esp_wifi_stop();
            return setup;
        }
        if (!esp_netif_create_default_wifi_sta())
            return false;
        wifi_config_t cfg{};
        memcpy(cfg.sta.ssid, wifi.name, sizeof(cfg.sta.ssid));
        memcpy(cfg.sta.password, wifi.key, sizeof(cfg.sta.password));
        if (wifi.key[0])
            cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        if (esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, Link, this) !=
                ESP_OK ||
            esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, Link, this) != ESP_OK ||
            esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK ||
            esp_wifi_set_config(WIFI_IF_STA, &cfg) != ESP_OK || esp_wifi_start() != ESP_OK)
            return false;
        station_ = true;
        retry_ = true;
        return true;
    }
    bool Station() const { return station_; }
    bool Poll(int64_t now) {
        if (!station_)
            return false;
        if (connected_) {
            if (!clockStarted_ && now >= sync_retry_) {
                esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
                clockStarted_ = esp_netif_sntp_init(&cfg) == ESP_OK;
                sync_retry_ = now + 15000;
            }
            return true;
        }
        if (now >= next_ && retry_.exchange(false)) {
            if (esp_wifi_connect() != ESP_OK)
                retry_ = true;
            next_ = now + 6000;
        }
        return false;
    }
};
}  // namespace pip
