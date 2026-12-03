Zafkiel 引擎

当前工程分为 engine（引擎）、editor（编辑器）、runtime（独立运行宿主）、
parser（反射生成器）和 engine_tests（单元及集成测试）。
渲染支持 OpenGL / Vulkan；目前完整构建、窗口及导出回归主要在 Linux 上验证。

获取与构建
----------
1. 安装 Git LFS，并初始化第三方子模块：
   git lfs install
   git submodule update --init --recursive
   git lfs pull

2. 使用支持 C++23 的编译器和 CMake 3.21 或更新版本。
   脚本编译及导出还需要 Mono、csc 和 Mono 4.5 标准程序集；
   窗口、图形驱动及 SDL 所需系统开发包也需要在宿主系统安装。
   仓库内的大型 LLVM、Vulkan 和 ICU 依赖使用 Git LFS，不能只下载指针文件。

3. 构建编辑器、Runtime 及测试：
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
   cmake --build build -j
   ctest --test-dir build --output-on-failure

   反射代码由构建过程生成，无需手工提交 generated 目录或 refl_files.txt。
   SDL 使用官方 release-3.4.22，不在配置时修改第三方源码。

Windows (Visual Studio 2022 x64)
------------------------------
安装 Visual Studio 的“使用 C++ 的桌面开发”组件和 Windows SDK，准备
vcpkg（建议 2025.10.17）。Windows x64 Mono 6.12.0.206 SDK 已随项目
通过 Git LFS 内置，无需单独安装 Mono 或 Unity；克隆后先执行 git lfs pull。
在 PowerShell 中设置本机路径后使用预设构建：
   $env:VCPKG_ROOT = 'C:/dev/vcpkg'
   cmake --preset windows-vs2022
   cmake --build --preset windows-debug
   ctest --preset windows-debug
vcpkg.json 声明 FreeType、ICU、shaderc、SPIRV-Cross 和 Vulkan loader。
Windows 使用这些依赖的 Windows 库，Linux 继续使用仓库已有依赖。
内置 Mono 解压到构建目录的 _deps 下，来源和许可见 3rdparty/mono/SOURCE.md。
需要替换 SDK 时可以显式传入 -DZAFKIEL_MONO_ROOT=完整的x64MonoSDK目录。
本机安装路径可以放在忽略提交的 CMakeUserPresets.json 中；不要提交
Unity/Mono、Visual Studio 或 vcpkg 的机器绝对路径和下载缓存。
Linux 不需要 Windows 预设或 vcpkg，仍使用上面的通用构建命令。
Windows 和 Linux 均使用 build 作为构建根目录。
Windows 程序输出到 build/bin/editor/Debug/editor.exe 和
build/bin/runtime/Debug/runtime.exe；资源及所需 DLL 随构建部署。
同一工作区切换操作系统或 CMake 生成器时，需要重新生成构建目录，
不能直接复用另一平台或工具链的 CMake 缓存。

运行与测试
----------
编辑器：build/bin/editor/editor，默认空白启动，通过“文件”菜单打开项目。
打开项目后，在文件（AssetBrowser）面板的空白处或文件夹上右键选择“新建场景”。
场景保存在当前/所选目录，自动使用不重名的 NewScene.zaf（及 .meta），并立即打开；
默认带一个主相机和方向光。将导入生成的 .model 从文件面板拖到场景层级空白处可创建根实例，
拖到实体行则创建为其子节点；保存场景后保留模型展开的实体、网格与材质引用。
Runtime：build/bin/runtime/runtime；开发时可用 --project 指定项目配置。
编辑器导出的 Runtime 目录自带 project.yaml，运行时不需要参数。
导出使用同一构建平台的 runtime_template，不是跨平台编译或资源包系统。

有真实显示环境与驱动时可手动运行：
   build/engine_tests/editor_gpu/editor_gpu_tests --opengl
   build/engine_tests/editor_gpu/editor_gpu_tests --vulkan
   build/engine_tests/editor_dialog_tests x11
   build/engine_tests/editor_dialog_tests wayland,x11
弹窗测试会自动选择取消、丢弃和保存；Wayland 回退测试需要 XWayland 且未安装 zenity。
也可配置 -DZAFKIEL_ENABLE_GPU_TESTS=ON，将图形回归纳入 CTest。

sandbox 素材策略
---------------
仅提交 Lantern 原始 glTF、bin 和配套贴图，来源及许可见模型目录的 SOURCE.txt。
复制 sandbox/project.example.yaml 为 sandbox/project.yaml 后可打开该本地项目。
示例不包含已保存场景，也未配置启动场景或项目脚本程序集。
实际运行前需要准备本地场景并设为启动场景。

导入生成的 *_generated、.meta、场景文件、本地项目配置、library、调试记录、
临时文件和备份不参与上传。已有本地素材及场景不会因忽略规则而被删除。
