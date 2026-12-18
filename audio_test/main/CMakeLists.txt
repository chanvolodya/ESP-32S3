idf_component_register(
    SRCS "main.c" "mic.c"
    INCLUDE_DIRS "."
    REQUIRES oled esp_driver_i2s esp_timer
)
