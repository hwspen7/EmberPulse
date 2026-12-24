idf_component_register(
    SRCS "keypad.cpp"
    INCLUDE_DIRS "."
    REQUIRES board driver esp_timer
)
