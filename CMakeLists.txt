cmake_minimum_required(VERSION 3.21)

project(Zafkiel)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/bigobj /Zc:__cplusplus)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "构建配置" FORCE)
endif()

option(ZAFKIEL_BUILD_EDITOR "构建编辑器" ON)
option(ZAFKIEL_BUILD_RUNTIME "构建独立游戏启动程序" ON)
include(CTest)

function(zafkiel_deploy_native_dependencies target)
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:${target}> $<TARGET_FILE_DIR:${target}>
            COMMAND_EXPAND_LISTS)
        if(EXISTS "${ZAFKIEL_MONO_RUNTIME_ROOT}/bin/MonoPosixHelper.dll")
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ZAFKIEL_MONO_RUNTIME_ROOT}/bin/MonoPosixHelper.dll" $<TARGET_FILE_DIR:${target}>)
        endif()
        if(EXISTS "${ZAFKIEL_MONO_RUNTIME_ROOT}/licenses")
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${ZAFKIEL_MONO_RUNTIME_ROOT}/licenses" $<TARGET_FILE_DIR:${target}>/licenses/mono)
        endif()
    endif()
endfunction()

add_subdirectory(3rdparty)

add_subdirectory(parser)

add_subdirectory(engine)

if(ZAFKIEL_BUILD_EDITOR)
    add_subdirectory(editor)
endif()

if(ZAFKIEL_BUILD_RUNTIME)
    add_subdirectory(runtime)
endif()

if(TARGET editor AND TARGET runtime)
    # Editor 只认识自身旁边的模板目录，不依赖源码工作区的绝对路径。
    if(WIN32)
        find_path(ZAFKIEL_MONO_PROFILE_DIRECTORY mscorlib.dll
            PATHS "${ZAFKIEL_MONO_RUNTIME_ROOT}/lib/mono/4.5" NO_DEFAULT_PATH REQUIRED
            DOC "发布模板使用的 Mono 4.5 标准库目录")
    else()
        find_path(ZAFKIEL_MONO_PROFILE_DIRECTORY mscorlib.dll
            PATHS /usr/lib/mono/4.5 /usr/local/lib/mono/4.5
            DOC "发布模板使用的 Mono 4.5 标准库目录")
    endif()
    if(IS_DIRECTORY "${ZAFKIEL_MONO_CONFIG}")
        unset(ZAFKIEL_MONO_CONFIG CACHE)
    endif()
    if(WIN32)
        find_file(ZAFKIEL_MONO_CONFIG config
            PATHS "${ZAFKIEL_MONO_RUNTIME_ROOT}/etc/mono" NO_DEFAULT_PATH)
    else()
        find_file(ZAFKIEL_MONO_CONFIG config PATHS /etc/mono /usr/local/etc/mono)
    endif()
    add_custom_target(runtime_export_template
        COMMAND ${CMAKE_COMMAND}
            -DRUNTIME_FILE=$<TARGET_FILE:runtime>
            -DRUNTIME_DIRECTORY=$<TARGET_FILE_DIR:runtime>
            -DDESTINATION=$<TARGET_FILE_DIR:editor>/runtime_template
            -DMONO_PROFILE=${ZAFKIEL_MONO_PROFILE_DIRECTORY}
            -DMONO_CONFIG=${ZAFKIEL_MONO_CONFIG}
            -DLAUNCHER=${CMAKE_SOURCE_DIR}/runtime/launch/runtime.sh
            -P ${CMAKE_SOURCE_DIR}/runtime/BuildTemplate.cmake
        DEPENDS runtime runtime_engine_assets
        VERBATIM)
    add_dependencies(editor runtime_export_template)
endif()

if(BUILD_TESTING)
    add_subdirectory(engine_tests)
endif()
