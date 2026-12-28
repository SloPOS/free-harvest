set(srcs "main.c" "hr_usb.c" "hr_wifi.c" "hr_http.c" "hr_mqtt.c"
        "hr_log.c" "hr_logring.c" "hr_capture.c" "hr_batchstore.c"
        "hr_compat.c" "hr_quiesce.c" "hr_reboot.c" "hr_netwatch.c"
        "hr_capstore.c")
# Reading the dryer's own batch logs - see hr_dryerfiles.h.
if(CONFIG_HR_BATCH_HISTORY)
    list(APPEND srcs "hr_dryerfiles.c")
endif()

idf_component_register(
    SRCS ${srcs}
    INCLUDE_DIRS "."
    EMBED_FILES "www/img/idle.png" "www/img/freeze.png"
                "www/img/dry.png" "www/img/heat.png"
                "www/img/icon-180.png" "www/img/icon-192.png"
                "www/img/icon-512.png" "www/manifest.webmanifest"
    REQUIRES hr_protocol nvs_flash esp_wifi esp_http_server esp_netif lwip esp_timer app_update esp_hw_support spiffs
)

# The page is embedded gzipped (see h_root). Compressed at build time, so
# www/index.html stays the only copy to edit. mtime=0 keeps builds repeatable.
idf_build_get_property(python PYTHON)
set(page_src "${CMAKE_CURRENT_SOURCE_DIR}/www/index.html")
set(page_gz "${CMAKE_CURRENT_BINARY_DIR}/index.html.gz")
add_custom_command(
    OUTPUT "${page_gz}"
    COMMAND ${python} "${CMAKE_CURRENT_SOURCE_DIR}/gzip_page.py" "${page_src}" "${page_gz}"
    DEPENDS "${page_src}" "${CMAKE_CURRENT_SOURCE_DIR}/gzip_page.py"
    VERBATIM)
add_custom_target(page_gz DEPENDS "${page_gz}")
target_add_binary_data(${COMPONENT_LIB} "${page_gz}" BINARY DEPENDS page_gz)
