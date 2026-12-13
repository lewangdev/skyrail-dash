idf_component_register(
    SRCS "main.c" "game.c" "tilt.c" "paint.c" "sfx.c" "cues.c" "speaker.c"
    INCLUDE_DIRS "."
    PRIV_INCLUDE_DIRS "../components/bsp/src"
    REQUIRES bsp esp_lcd esp_timer esp_hw_support esp_system nvs_flash
)
