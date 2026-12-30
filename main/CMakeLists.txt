# Generated Lucky Calendar fonts (tools/gen_fonts.py), one family per language.
file(GLOB LC_FONT_SOURCES
     "${CMAKE_CURRENT_LIST_DIR}/../assets/fonts/lucky-calendar/*.c")
# Generated fortune artwork (tools/gen_fortune_art.py).
file(GLOB LC_IMAGE_SOURCES
     "${CMAKE_CURRENT_LIST_DIR}/../assets/images/lucky-calendar/*.c")

idf_component_register(
    SRCS "main.c"
         "lc_almanac.c"
         "lc_audio.c"
         "lc_blufi_security.c"
         "lc_calendar.c"
         "lc_fonts.c"
         "lc_format.c"
         "lc_fortune.c"
         "lc_fortune_en.c"
         "lc_fortune_zh_hans.c"
         "lc_fortune_zh_hant.c"
         "lc_nav.c"
         "lc_net.c"
         "lc_options.c"
         "lc_sfx.c"
         "lc_store.c"
         "lc_text.c"
         "lc_text_en.c"
         "lc_text_zh_hans.c"
         "lc_text_zh_hant.c"
         "lc_time.c"
         "lc_ui.c"
         ${LC_FONT_SOURCES}
         ${LC_IMAGE_SOURCES}
    INCLUDE_DIRS "."
    EMBED_FILES "../data/almanac/2023.bin" "../data/almanac/2024.bin" "../data/almanac/2025.bin"
                "../data/almanac/2026.bin" "../data/almanac/2027.bin" "../data/almanac/2028.bin"
                "../data/almanac/2029.bin" "../data/almanac/2030.bin" "../data/almanac/2031.bin"
    REQUIRES bsp bt esp_event esp_http_client esp_hw_support esp_netif esp_timer esp_wifi
             mbedtls nvs_flash
)
