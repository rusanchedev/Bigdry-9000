idf_component_register(
    SRCS "../comun/bigdry_proto.c" "../comun/bigdry_control.c" "../comun/bigdry_sht40.c"
         "../comun/bigdry_zumbador.c" "../comun/bigdry_ds18b20.c" "../comun/bigdry_nivel.c" "../comun/bigdry_prog.c"
    INCLUDE_DIRS "../comun")
# Tiempos en ms con int32 que dan la vuelta a los 24,8 días: la resta con vuelta debe estar definida
target_compile_options(${COMPONENT_LIB} PRIVATE -fwrapv)
