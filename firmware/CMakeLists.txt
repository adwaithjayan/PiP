idf_component_register(SRCS "pip.cc" INCLUDE_DIRS "."
    EMBED_TXTFILES "portal/wifi_configuration.html"
    PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_spi
        esp_driver_sdspi esp_driver_usb_serial_jtag esp_psram esp_timer esp_wifi
        esp_event esp_netif esp_http_client esp_http_server fatfs nvs_flash
        mbedtls sdmmc lwip esp_hw_support)
