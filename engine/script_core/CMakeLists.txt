if(WIN32)
    find_program(ZAFKIEL_CSC NAMES csc csc.exe
        HINTS "${CMAKE_GENERATOR_INSTANCE}/MSBuild/Current/Bin/Roslyn"
              "${ZAFKIEL_MONO_RUNTIME_ROOT}/bin" "${ZAFKIEL_MONO_RUNTIME_ROOT}/lib/mono/4.5" REQUIRED)
    target_compile_definitions(engine PUBLIC ZAFKIEL_CSC_PATH="${ZAFKIEL_CSC}")
else()
    set(ZAFKIEL_CSC csc)
    target_compile_definitions(engine PUBLIC ZAFKIEL_CSC_PATH="csc")
endif()
file(GLOB SCRIPT_CORE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cs")
add_custom_target(
    script_core
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/bin
    COMMAND "${ZAFKIEL_CSC}" -target:library
                -debug:portable 
                -out:${CMAKE_BINARY_DIR}/bin/ScriptCore.dll 
                ${SCRIPT_CORE_SOURCES}
    VERBATIM
)
