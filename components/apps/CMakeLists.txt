idf_component_register(
    SRCS
        "kitchen_guard/kitchen_guard_app.cpp"
        "heart_rate/heart_rate_app.cpp"
    INCLUDE_DIRS "." "kitchen_guard" "heart_rate"
    REQUIRES app_manager board display keypad sensors lvgl esp_timer
)
