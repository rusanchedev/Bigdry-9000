idf_component_register(
    SRCS "main.c" "hw_pantalla.c" "ui.c" "enlace.c" "logo_piezas.c"
    INCLUDE_DIRS "." EMBED_FILES "montserrat.ttf"
    REQUIRES comun_componente esp_lcd driver esp_timer nvs_flash)
