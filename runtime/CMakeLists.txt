# 查找所有源文件
file(GLOB_RECURSE HEADER_FILES CONFIGURE_DEPENDS src/*.h src/*.hpp src/*.tpp)
file(GLOB_RECURSE SOURCE_FILES CONFIGURE_DEPENDS src/*.cpp src/*.c)

add_executable(runtime
    ${HEADER_FILES}
    ${SOURCE_FILES}
)

set_target_properties(runtime PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/runtime
)

target_include_directories(runtime PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Runtime 包含宿主专属的启动与运行流程，通用能力与预编译头由 Engine 提供。
target_link_libraries(runtime PRIVATE engine)
zafkiel_deploy_engine_assets(runtime $<TARGET_FILE_DIR:runtime>)
zafkiel_deploy_native_dependencies(runtime)
