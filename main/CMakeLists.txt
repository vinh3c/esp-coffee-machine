idf_component_register(SRCS "app_main.cpp" "pressure_relief_valve.cpp" "wifi_manager.cpp"
                            "portal_dns.cpp" "dns_reply.cpp" "web_server.cpp" "updater.cpp"
                            "version.cpp" "function_tests.cpp" "boiler_heater.cpp"
                            "name_rules.cpp" "device_name.cpp"
                       INCLUDE_DIRS "."
                       EMBED_TXTFILES "web/manifest.webmanifest"
                       EMBED_FILES "web/apple-touch-icon.png" "web/icon-192.png"
                                   "web/icon-512.png" "web/favicon.ico"
                       PRIV_REQUIRES esp_driver_gpio esp_wifi esp_netif esp_event nvs_flash
                                     esp_http_server esp_http_client esp_https_ota app_update
                                     bootloader_support esp_app_format esp_timer json lwip
                                     mbedtls spi_flash)

# The page and Vue, joined and compressed from main/web.
idf_build_get_property(python PYTHON)
set(web_script "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/build_web.py")
set(web_output "${CMAKE_CURRENT_BINARY_DIR}/web")
file(GLOB_RECURSE web_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/*.html"
     "${CMAKE_CURRENT_SOURCE_DIR}/web/*.css" "${CMAKE_CURRENT_SOURCE_DIR}/web/*.js")
add_custom_command(OUTPUT "${web_output}/index.html" "${web_output}/vue.js.gz"
                   COMMAND ${python} "${web_script}" "${web_output}"
                   DEPENDS "${web_script}" ${web_sources}
                   VERBATIM)
target_add_binary_data(${COMPONENT_LIB} "${web_output}/index.html" TEXT)
target_add_binary_data(${COMPONENT_LIB} "${web_output}/vue.js.gz" BINARY)
