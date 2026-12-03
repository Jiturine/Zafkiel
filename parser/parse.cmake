macro(parse_module module_name module_dir refl_macro_file)
    string(TOLOWER ${module_name} module_name_lower)
    find_program(ZAFKIEL_REFLECTION_CLANG NAMES clang)
    set(reflection_resource_args)
    if(ZAFKIEL_REFLECTION_CLANG)
        execute_process(COMMAND ${ZAFKIEL_REFLECTION_CLANG} -print-resource-dir
            OUTPUT_VARIABLE reflection_resource_dir OUTPUT_STRIP_TRAILING_WHITESPACE)
        list(APPEND reflection_resource_args "-resource-dir=${reflection_resource_dir}")
    endif()
    add_custom_command(
        OUTPUT ${module_dir}/generated/${module_name}ReflGenerate.cpp
        WORKING_DIRECTORY $<TARGET_FILE_DIR:parser>
        COMMAND $<TARGET_FILE:parser>
            ${module_name}                          # 项目名
            ${module_dir}/precompile/refl_files.txt # 记录了所有需要解析的文件路径的txt文件路径
            ${module_dir}/generated                 # 输出目录
            ${module_dir}                           # 根目录
            ${refl_macro_file}                      # 反射宏文件所在路径
            "-I$<JOIN:$<TARGET_PROPERTY:${module_name_lower},INCLUDE_DIRECTORIES>,;-I>"
            -include ${CMAKE_SOURCE_DIR}/engine/precompile/pch.h
            ${reflection_resource_args}
        COMMAND_EXPAND_LISTS
        DEPENDS parser ${refl_macro_file} ${reflection_files}
                ${module_dir}/precompile/refl_files.txt
        COMMENT "Generating reflection code..."
    )
endmacro()


