idf_component_register(SRCS "main.cpp" "network.cpp" "ota.cpp" "web.cpp" "display.cpp" "menu.cpp" "vendor/qrcodegen.c"
    INCLUDE_DIRS "."
    REQUIRES app_update bootloader_support driver esp_event esp_http_client esp_netif
             esp_timer esp_wifi esp_psram mbedtls nvs_flash esp_driver_usb_serial_jtag
             esp_system esp_hw_support lwip json esp_https_server mdns)
