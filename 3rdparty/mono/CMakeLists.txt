if(WIN32)
    include(WindowsRuntime.cmake)
    add_library(mono SHARED IMPORTED GLOBAL)
    set_target_properties(mono PROPERTIES
        IMPORTED_LOCATION "${ZAFKIEL_MONO_DLL}"
        IMPORTED_IMPLIB "${ZAFKIEL_MONO_IMPORT_LIBRARY}")
    if(EXISTS "${ZAFKIEL_MONO_RUNTIME_ROOT}/include/mono-2.0")
        target_include_directories(mono INTERFACE "${ZAFKIEL_MONO_RUNTIME_ROOT}/include/mono-2.0")
    else()
        target_include_directories(mono INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    endif()
    target_compile_definitions(mono INTERFACE ZAFKIEL_MONO_DEFAULT_ROOT="${ZAFKIEL_MONO_RUNTIME_ROOT}")
    return()
endif()
add_library(mono STATIC IMPORTED GLOBAL)

if(UNIX)
    set_target_properties(mono PROPERTIES
        IMPORTED_LOCATION  ${CMAKE_CURRENT_SOURCE_DIR}/lib/linux/libmonosgen-2.0.a
    )
endif()

target_include_directories(mono INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Mono 静态链接进宿主后，标准库的本机辅助模块仍需回调 mono_* 符号。
    target_link_options(mono INTERFACE "LINKER:--export-dynamic-symbol=mono_*")
endif()
