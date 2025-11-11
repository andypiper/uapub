idf_component_register(
    SRCS "main.c" "uapub.c"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash esp_http_server esp_wifi json
)
