idf_component_register(
    SRCS "display_driver.cpp"
    INCLUDE_DIRS "."
    REQUIRES board lvgl lvgl_esp32_drivers esp_timer
)
