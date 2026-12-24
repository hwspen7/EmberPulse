idf_component_register(
    SRCS
        "app_manager.cpp"
        "launcher_ui.cpp"
    INCLUDE_DIRS "."
    REQUIRES board display keypad lvgl
)
