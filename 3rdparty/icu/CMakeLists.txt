# ICU — International Components for Unicode
if(WIN32)
    find_package(ICU REQUIRED COMPONENTS uc i18n data)
    add_library(icu INTERFACE)
    target_link_libraries(icu INTERFACE ICU::uc ICU::i18n ICU::data)
    return()
endif()
# 预编译共享库, 参照 vulkanSDK 集成模式

add_library(icudata SHARED IMPORTED)
set_target_properties(icudata PROPERTIES
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/lib/libicudata.so.78
    INTERFACE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_library(icuuc SHARED IMPORTED)
set_target_properties(icuuc PROPERTIES
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/lib/libicuuc.so.78
    INTERFACE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(icuuc INTERFACE icudata)

add_library(icui18n SHARED IMPORTED)
set_target_properties(icui18n PROPERTIES
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/lib/libicui18n.so.78
    INTERFACE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(icui18n INTERFACE icuuc)

# 聚合目标, 方便一次性链接所有 ICU 组件
add_library(icu INTERFACE)
target_link_libraries(icu INTERFACE icui18n icuuc icudata)
