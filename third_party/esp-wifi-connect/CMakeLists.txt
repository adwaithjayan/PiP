message("78/esp_wifi_connect: IDF_VERSION_MAJOR is ${IDF_VERSION_MAJOR}")

if(IDF_VERSION_MAJOR GREATER_EQUAL 6)
    set(PORTAL_ASSETS "assets")
    if(CONFIG_BOARD_TYPE_PIP_ZERO)
        set(PORTAL_ASSETS "${CMAKE_CURRENT_LIST_DIR}/../../main/boards/pip-zero/portal")
    endif()
    message("78/esp_wifi_connect: idf_component_register for v6 used")

    idf_component_register(
        SRCS
            "wifi_manager.cc"
            "wifi_configuration_ap.cc"
            "wifi_station.cc"
            "ssid_manager.cc"
            "dns_server.cc"
        INCLUDE_DIRS
            "include"
        EMBED_TXTFILES
            "${PORTAL_ASSETS}/wifi_configuration.html"
            "${PORTAL_ASSETS}/wifi_configuration_done.html"
        REQUIRES "esp_timer" "esp_http_server" "esp_wifi" "nvs_flash"
    )
    if(CONFIG_BOARD_TYPE_PIP_ZERO)
        target_compile_definitions(${COMPONENT_LIB} PRIVATE WIFI_PORTAL_PAIRING_PIN)
    endif()
else()
    # v5
    message("78/esp_wifi_connect: idf_component_register for v5 used")

    idf_component_register(
        SRCS
            "wifi_manager.cc"
            "wifi_configuration_ap.cc"
            "wifi_station.cc"
            "ssid_manager.cc"
            "dns_server.cc"
        INCLUDE_DIRS
            "include"
        EMBED_TXTFILES
            "assets/wifi_configuration.html"
            "assets/wifi_configuration_done.html"
        REQUIRES "esp_timer" "esp_http_server" "esp_wifi" "nvs_flash" "json"
    )
endif()

