idf_component_register(
    SRCS "main.c" "settings.c" "settings_view.c" "settings_runtime.c"
         "game.c" "tilt.c" "paint.c" "sfx.c" "cues.c" "speaker.c"
    INCLUDE_DIRS "."
    PRIV_INCLUDE_DIRS "../components/bsp/src"
    REQUIRES bsp esp_lcd esp_timer esp_hw_support esp_system nvs_flash
)

if(SKYRAIL_EN)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE SKYRAIL_EN=1 SETTINGS_EN=1)
endif()
