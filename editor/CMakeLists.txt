# 查找所有源文件
file(GLOB_RECURSE HEADER_FILES src/*.h src/*.hpp src/*.tpp)
file(GLOB_RECURSE SOURCE_FILES src/*.cpp src/*.c )

# 查找需要解析反射的文件
file(GLOB_RECURSE reflection_files 
${CMAKE_CURRENT_SOURCE_DIR}/src/*.h
${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp
)

# 将reflection_files的内容写入txt，方便parser读取
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/precompile/refl_files.txt.in 
    ${CMAKE_CURRENT_SOURCE_DIR}/precompile/refl_files.txt
)

include(${CMAKE_SOURCE_DIR}/parser/parse.cmake)
parse_module(
    Editor 
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/engine/src/Core/Meta/Reflection/Refl.h
)

# generated文件为parser自动生成
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/EditorReflGenerate.h
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/EditorReflGenerate.cpp
    PROPERTIES GENERATED TRUE
)

list(REMOVE_ITEM SOURCE_FILES ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/main.cpp)

# 集成测试复用编辑器的正式代码，但不把测试代码编入发布程序。
add_library(editor_runtime STATIC
    ${HEADER_FILES} 
    ${SOURCE_FILES}
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/EditorReflGenerate.h
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/EditorReflGenerate.cpp
)

add_executable(editor src/editor/main.cpp)
target_link_libraries(editor PRIVATE editor_runtime)

set_target_properties(editor PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/editor
)

file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/assets
    DESTINATION ${CMAKE_BINARY_DIR}/bin/editor
)

# 每次构建都同步运行时 shader 和字体；如果只在配置阶段复制，
# 普通增量构建后程序仍可能使用旧资源。
zafkiel_deploy_engine_assets(editor $<TARGET_FILE_DIR:editor>)
add_custom_command(TARGET editor_engine_assets POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:editor>/assets
)

target_include_directories(editor_runtime PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/generated
)

target_precompile_headers(editor_runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../engine/precompile/pch.h )

target_link_libraries(editor_runtime PUBLIC engine filewatch)

add_custom_target(
    editor_refl_dependency
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/generated/EditorReflGenerate.cpp
)

# 让editor目标依赖反射代码生成
add_dependencies(editor_runtime editor_refl_dependency)
zafkiel_deploy_native_dependencies(editor)
