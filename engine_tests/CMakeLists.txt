include(${CMAKE_SOURCE_DIR}/3rdparty/catch2/extras/Catch.cmake)
if(WIN32)
    set(CMAKE_CATCH_DISCOVER_TESTS_DISCOVERY_MODE PRE_TEST)
endif()

file(GLOB_RECURSE SOURCE_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/unit/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/unit/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp
)

add_executable(engine_tests ${SOURCE_FILES})

target_link_libraries(engine_tests PRIVATE Catch2::Catch2WithMain engine)

catch_discover_tests(engine_tests)

# 编辑器根组件使用正式编辑器代码，测试仍集中放在 engine_tests 中。
if(TARGET editor_runtime)
    add_executable(editor_ui_tests integration/editor_ui.cpp)
    target_link_libraries(editor_ui_tests PRIVATE Catch2::Catch2WithMain editor_runtime)
    catch_discover_tests(editor_ui_tests)

    add_executable(editor_scene_tests integration/editor_scenes.cpp)
    target_link_libraries(editor_scene_tests PRIVATE Catch2::Catch2WithMain editor_runtime)
    catch_discover_tests(editor_scene_tests)

    add_executable(editor_project_tests integration/editor_project.cpp)
    target_link_libraries(editor_project_tests PRIVATE Catch2::Catch2WithMain editor_runtime)
    catch_discover_tests(editor_project_tests)

    add_executable(editor_asset_workflow_tests integration/editor_asset_workflow.cpp)
    target_link_libraries(editor_asset_workflow_tests PRIVATE Catch2::Catch2WithMain editor_runtime)
    catch_discover_tests(editor_asset_workflow_tests)

    if(TARGET runtime_export_template)
        add_executable(export_runtime_tests integration/export_runtime.cpp)
        target_link_libraries(export_runtime_tests PRIVATE editor_runtime)
        add_dependencies(export_runtime_tests runtime_export_template)
    endif()

    add_executable(editor_gpu_tests integration/runtime_gpu.cpp)
    target_compile_definitions(editor_gpu_tests PRIVATE ZAFKIEL_EDITOR_HOST)
    target_link_libraries(editor_gpu_tests PRIVATE editor_runtime)
    set_target_properties(editor_gpu_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/editor_gpu)
    zafkiel_deploy_engine_assets(editor_gpu_tests $<TARGET_FILE_DIR:editor_gpu_tests>)
    add_custom_command(TARGET editor_gpu_tests_engine_assets POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/editor/assets
                $<TARGET_FILE_DIR:editor_gpu_tests>/assets)

    # 原生弹窗回归需真实的 X11/XWayland 显示；测试输入不编入编辑器。
    if(UNIX AND NOT APPLE)
        find_package(X11 QUIET)
        if(X11_FOUND)
            add_executable(editor_dialog_tests integration/editor_dialog.cpp)
            target_link_libraries(editor_dialog_tests PRIVATE editor_runtime X11::X11)
        endif()
    endif()

    # Mono 的生命周期是进程级的，单独运行集成测试。
    add_executable(editor_script_tests integration/editor_script_session.cpp)
    target_link_libraries(editor_script_tests PRIVATE editor_runtime)
    add_dependencies(editor_script_tests script_core)
    add_test(NAME editor_script_session_integration
        COMMAND editor_script_tests ${CMAKE_BINARY_DIR}/bin/ScriptCore.dll)
    set_tests_properties(editor_script_session_integration PROPERTIES
        TIMEOUT 60 RUN_SERIAL TRUE)

    add_executable(editor_project_script_tests integration/editor_project_scripts.cpp)
    target_link_libraries(editor_project_script_tests PRIVATE editor_runtime)
    add_dependencies(editor_project_script_tests script_core)
    add_test(NAME editor_project_script_integration
        COMMAND editor_project_script_tests ${CMAKE_BINARY_DIR}/bin/ScriptCore.dll)
    set_tests_properties(editor_project_script_integration PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)
endif()

if(TARGET runtime)
    add_test(NAME runtime_entry_smoke COMMAND runtime --help)
    add_test(NAME runtime_missing_project COMMAND runtime --project ${CMAKE_CURRENT_BINARY_DIR}/missing-project.yaml)
    set_tests_properties(runtime_missing_project PROPERTIES WILL_FAIL TRUE)

    # 复用 Runtime 的正式资源管理器，但测试代码仍只放在 engine_tests。
    add_executable(runtime_asset_tests
        integration/runtime_assets.cpp
        ${CMAKE_SOURCE_DIR}/runtime/src/runtime/Resource/RuntimeAssetManager.cpp
        ${CMAKE_SOURCE_DIR}/runtime/src/runtime/Function/Scene/RuntimeSceneManager.cpp
        ${CMAKE_SOURCE_DIR}/runtime/src/runtime/Function/Script/RuntimeScriptSession.cpp)
    target_include_directories(runtime_asset_tests PRIVATE ${CMAKE_SOURCE_DIR}/runtime/src)
    target_link_libraries(runtime_asset_tests PRIVATE Catch2::Catch2WithMain engine)
    catch_discover_tests(runtime_asset_tests)

    add_executable(runtime_script_tests integration/runtime_scripts.cpp
        ${CMAKE_SOURCE_DIR}/runtime/src/runtime/Resource/RuntimeAssetManager.cpp
        ${CMAKE_SOURCE_DIR}/runtime/src/runtime/Function/Scene/RuntimeSceneManager.cpp
        ${CMAKE_SOURCE_DIR}/runtime/src/runtime/Function/Script/RuntimeScriptSession.cpp)
    target_include_directories(runtime_script_tests PRIVATE ${CMAKE_SOURCE_DIR}/runtime/src)
    target_link_libraries(runtime_script_tests PRIVATE engine)
    add_test(NAME runtime_script_integration COMMAND runtime_script_tests ${CMAKE_BINARY_DIR}/bin/ScriptCore.dll)
    set_tests_properties(runtime_script_integration PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)

    file(GLOB_RECURSE RUNTIME_HOST_SOURCES ${CMAKE_SOURCE_DIR}/runtime/src/runtime/*.cpp)
    add_executable(runtime_gpu_tests integration/runtime_gpu.cpp ${RUNTIME_HOST_SOURCES})
    target_include_directories(runtime_gpu_tests PRIVATE ${CMAKE_SOURCE_DIR}/runtime/src)
    target_link_libraries(runtime_gpu_tests PRIVATE engine)
    set_target_properties(runtime_gpu_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/runtime_gpu)
    zafkiel_deploy_engine_assets(runtime_gpu_tests $<TARGET_FILE_DIR:runtime_gpu_tests>)
endif()

file(GLOB GPU_TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/integration/gpu/*.cpp)
add_executable(render_gpu_tests ${GPU_TEST_SOURCES})
target_link_libraries(render_gpu_tests PRIVATE engine)
set_target_properties(render_gpu_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/gpu)
zafkiel_deploy_engine_assets(render_gpu_tests $<TARGET_FILE_DIR:render_gpu_tests>)
add_custom_command(TARGET render_gpu_tests_engine_assets POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:render_gpu_tests>/test_assets)

# GPU 测试需要真实的显示环境和驱动；默认正常构建，按需加入 CTest 执行。
option(ZAFKIEL_ENABLE_GPU_TESTS "Register display-dependent GPU integration tests" OFF)
if(ZAFKIEL_ENABLE_GPU_TESTS)
    foreach(backend opengl vulkan)
        if(TARGET export_runtime_tests)
            add_test(NAME export_runtime_${backend} COMMAND export_runtime_tests
                $<TARGET_FILE_DIR:editor>/runtime_template --${backend})
            set_tests_properties(export_runtime_${backend} PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE LABELS gpu)
        endif()
        add_test(NAME render_gpu_${backend} COMMAND render_gpu_tests --${backend})
        set_tests_properties(render_gpu_${backend} PROPERTIES
            WORKING_DIRECTORY $<TARGET_FILE_DIR:render_gpu_tests> TIMEOUT 120 RUN_SERIAL TRUE LABELS gpu)
        if(TARGET runtime_gpu_tests)
            add_test(NAME runtime_gpu_${backend} COMMAND runtime_gpu_tests --${backend})
            set_tests_properties(runtime_gpu_${backend} PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE LABELS gpu)
        endif()
        if(TARGET editor_gpu_tests)
            add_test(NAME editor_gpu_${backend} COMMAND editor_gpu_tests --${backend})
            set_tests_properties(editor_gpu_${backend} PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE LABELS gpu)
        endif()
    endforeach()
endif()

if(WIN32)
    get_property(test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(test_target IN LISTS test_targets)
        get_target_property(test_type ${test_target} TYPE)
        if(test_type STREQUAL "EXECUTABLE")
            zafkiel_deploy_native_dependencies(${test_target})
        endif()
    endforeach()
endif()
