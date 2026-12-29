idf_component_register(SRCS "app_main.cpp" "pressure_relief_valve.cpp" "wifi_manager.cpp"
                            "portal_dns.cpp" "dns_reply.cpp" "web_server.cpp" "updater.cpp"
                            "version.cpp" "function_tests.cpp" "boiler_heater.cpp"
                            "name_rules.cpp" "device_name.cpp"
                       INCLUDE_DIRS "."
                       EMBED_TXTFILES "web/index.html" "web/manifest.webmanifest"
                       EMBED_FILES "web/apple-touch-icon.png" "web/icon-192.png"
                                   "web/icon-512.png" "web/favicon.ico"
                       PRIV_REQUIRES esp_driver_gpio esp_wifi esp_netif esp_event nvs_flash
                                     esp_http_server esp_http_client esp_https_ota app_update
                                     bootloader_support esp_app_format esp_timer json lwip
                                     mbedtls spi_flash)
