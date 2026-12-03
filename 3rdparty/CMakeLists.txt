if (NOT TARGET spdlog)
    add_subdirectory(spdlog)
endif()

if (NOT TARGET Catch2)
    add_subdirectory(catch2)
endif()

if (NOT TARGET mono)
    add_subdirectory(mono)
endif()

if (NOT TARGET EnTT)
    add_subdirectory(entt)
endif()

if (NOT TARGET SDL3::SDL3)
    set(SDL_OPENGLES OFF)
    add_subdirectory(SDL)
endif()

if (NOT TARGET glad)
    add_subdirectory(glad)
endif()

if (NOT TARGET glm)
    if(WIN32)
        set(GLM_BUILD_LIBRARY OFF CACHE BOOL "Use header-only GLM" FORCE)
    endif()
    add_subdirectory(glm)
endif()

if (NOT TARGET yaml-cpp)
    add_subdirectory(yaml-cpp)
endif()

if (NOT TARGET stb_image)
    add_subdirectory(stb_image)
endif()

if (NOT TARGET filewatch)
    add_subdirectory(filewatch)
endif()

if (NOT TARGET assimp)
    set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
    set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory(assimp)
endif()

if (NOT TARGET vulkan)
    add_subdirectory(vulkanSDK)
endif()

if (NOT WIN32 AND NOT TARGET shaderc_util)
    add_subdirectory(shaderc)
endif()

if (NOT TARGET msdf-atlas-gen)
    if(WIN32)
        set(MSDF_ATLAS_DYNAMIC_RUNTIME ON CACHE BOOL "" FORCE)
        set(MSDFGEN_DYNAMIC_RUNTIME ON CACHE BOOL "" FORCE)
        set(MSDF_ATLAS_BUILD_STANDALONE OFF CACHE BOOL "" FORCE)
    endif()
    set(MSDF_ATLAS_USE_VCPKG off)
    set(MSDF_ATLAS_USE_SKIA OFF CACHE BOOL "" FORCE)
    add_subdirectory(msdf-atlas-gen)
endif()

if (NOT TARGET peglib)
    set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory(cpp-peglib)
endif()

if (NOT TARGET icuuc)
    add_subdirectory(icu)
endif()
