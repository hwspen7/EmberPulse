idf_component_register(
    SRCS
        "rd03_radar.cpp"
        "max30102.cpp"
        "kitchen_sensors.cpp"
    INCLUDE_DIRS "."
    REQUIRES board driver esp_timer
)
