# Generated Lucky Calendar fonts (tools/gen_fonts.py), one family per language.
file(GLOB LC_FONT_SOURCES
     "${CMAKE_CURRENT_LIST_DIR}/../assets/fonts/lucky-calendar/*.c")

idf_component_register(
    SRCS "main.c"
         "lc_almanac.c"
         "lc_blufi_security.c"
         "lc_calendar.c"
         "lc_fonts.c"
         "lc_format.c"
         "lc_nav.c"
         "lc_net.c"
         "lc_options.c"
         "lc_store.c"
         "lc_text.c"
         "lc_text_en.c"
         "lc_text_zh_hans.c"
         "lc_text_zh_hant.c"
         "lc_time.c"
         "lc_ui.c"
         ${LC_FONT_SOURCES}
    INCLUDE_DIRS "."
    # Bundled 2027 almanac; newer years are downloaded (see lc_net.c).
    EMBED_FILES "../data/almanac/2027.bin"
    REQUIRES bsp bt esp_event esp_http_client esp_hw_support esp_netif esp_timer esp_wifi
             mbedtls nvs_flash
)
