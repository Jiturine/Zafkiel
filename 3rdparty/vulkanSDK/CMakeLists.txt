if(WIN32)
    find_package(Vulkan REQUIRED)
    find_package(unofficial-shaderc CONFIG REQUIRED)
    find_package(spirv_cross_core CONFIG REQUIRED)
    find_package(spirv_cross_glsl CONFIG REQUIRED)
    find_package(spirv_cross_reflect CONFIG REQUIRED)
    add_library(vulkan INTERFACE)
    target_link_libraries(vulkan INTERFACE Vulkan::Vulkan)
    target_compile_definitions(vulkan INTERFACE VULKAN_HPP_ENABLE_DYNAMIC_LOADER_TOOL=0)
    add_library(shaderc_shared INTERFACE)
    target_link_libraries(shaderc_shared INTERFACE unofficial::shaderc::shaderc)
    add_library(spirv_cross INTERFACE)
    target_link_libraries(spirv_cross INTERFACE spirv-cross-core spirv-cross-glsl spirv-cross-reflect)
    return()
endif()
add_library(vulkan SHARED IMPORTED GLOBAL)
set_target_properties(vulkan PROPERTIES
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/lib/libvulkan.so.1
)

add_library(shaderc_shared SHARED IMPORTED)
set_target_properties(shaderc_shared PROPERTIES
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/lib/libshaderc_shared.so.1
)

add_library(spirv_cross INTERFACE)
target_link_libraries(spirv_cross INTERFACE 
    ${CMAKE_CURRENT_SOURCE_DIR}/lib/libspirv-cross-core.a
    ${CMAKE_CURRENT_SOURCE_DIR}/lib/libspirv-cross-reflect.a
    ${CMAKE_CURRENT_SOURCE_DIR}/lib/libspirv-cross-glsl.a
)

target_include_directories(vulkan INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
# 由 SDL 提供唯一的 vkGetInstanceProcAddr，禁用 Vulkan-Hpp 自行加载第二份动态库。
target_compile_definitions(vulkan INTERFACE VULKAN_HPP_ENABLE_DYNAMIC_LOADER_TOOL=0)
