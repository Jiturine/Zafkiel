# Zafkiel

基于 **C++23** 的个人游戏引擎项目，包含 **OpenGL / Vulkan 双后端渲染、保留式UI框架、场景编辑器、C# 脚本与独立 Runtime**。项目核心围绕图形资源管理、渲染架构和编辑器工具链。

## Editor 预览

![Zafkiel Editor：Sponza 场景编辑与属性面板](docs/images/editor-sponza.jpg)

## 技术栈与依赖

| 范围 | 技术 / 第三方依赖 | 项目实现的部分 |
| --- | --- | --- |
| 语言与构建 | C++23、C#、GLSL、CMake | 模块组织、反射代码生成、平台构建与资源部署 |
| 平台与图形 | SDL3、OpenGL 4.6、Vulkan 1.4、GLAD | 平台封装、双后端 RHI、RenderGraph 与渲染 Pass |
| Shader | shaderc、SPIRV-Cross、cpp-peglib | 声明预处理、跨后端绑定映射与反射数据接入 |
| 场景与数学 | EnTT、GLM | World / Entity 封装、层级、变换和场景管理 |
| 模型与数据 | Assimp、stb、yaml-cpp | 资产导入管线、句柄与依赖管理、序列化协议 |
| UI 与文本 | ICU、FreeType、msdf-atlas-gen | Widget 系统、布局与交互、Docking、字体图集管理 |
| 脚本与工具 | Mono、libclang、Mustache、filewatch | 脚本绑定与重载会话、C++ 反射注册代码生成 |
| 日志与测试 | spdlog、Catch2、CTest | 单元测试、工作流集成测试与 GPU 读回校验 |

## 核心实现

### 双后端 RHI 与 Shader 工具链

- 自行设计图形抽象层，统一纹理、缓冲区、纹理视图、图形 / 计算管线、命令列表与资源状态，分别实现 OpenGL 和 Vulkan 后端。
- 封装 GPU submission、完成状态查询与延迟资源释放，供资源池、动态 Uniform Buffer 和异步读回使用。
- 基于 shaderc 和 SPIRV-Cross 构建 Shader 编译与反射流程；自行实现 GLSL 资源声明预处理、绑定映射及 Uniform 数据填充，使上层 Pass 共用 Shader 源码。

### RenderGraph 与延迟渲染

- 自行实现 RenderGraph：显式声明 Pass 的资源读写，分析依赖、拓扑排序、裁剪无效 Pass，并生成资源状态转换。
- 按 mip / array layer 跟踪纹理子资源状态，支持资源导入、导出和纹理视图；资源池结合生命周期与 GPU submission 管理复用时机。
- 实现基于金属度 / 粗糙度的直接光照 PBR、方向光阴影与 PCF、运动向量、TAA、色调映射和 Gamma 转换。
- TAA 历史按场景与相机分别维护，处理视口尺寸变化、相机跳切及物体运动，支持多个独立 Scene View。
- 利用 Entity ID 缓冲区异步读回实现视口拾取，通过请求标识过滤过期结果，避免切换场景后错误选中实体。

### 保留模式 UI 与可停靠编辑器

- 自行实现 Widget 树、布局与绘制元素收集、命中测试、事件路由、键盘焦点、鼠标捕获、拖放和弹出菜单。
- 实现按钮、输入框、滚动视图、列表、树、分割布局等控件，以及编辑器标签页、分区停靠和浮动面板。
- 基于 ICU 处理文本字素边界与换行，配合 SDL 文本输入支持中文输入；基于 FreeType / MSDF 库实现按需字形生成、多页字体图集管理与 UI 文本渲染。
- 提供 Scene View、Game View、Scene Hierarchy、Inspector 和 Asset Browser；支持实体拾取、变换 Gizmo、模型拖放实例化、节点聚焦、子树删除及场景保存。

### 场景、反射与资产系统

- 基于 **EnTT** 管理实体与组件，在其上实现 World、稳定 UUID、父子层级及局部 / 世界变换；重设父节点时支持保持局部变换或世界变换。
- 自行实现运行时类型 / 字段 / 枚举反射及通用序列化接口。构建期工具使用 **libclang** 解析带反射标记的 C++ 声明，通过 Mustache 模板生成注册代码，服务于 Inspector 和序列化。
- 使用 YAML 保存场景、材质和元数据，使用二进制数据保存 Mesh 等资源；通过 AssetHandle 与 `.meta` 建立稳定引用并记录依赖。
- 基于 **Assimp** 解析模型，自行实现模型层级、Mesh、材质和纹理的导入转换与依赖登记。glTF 材质支持基础色因子、纹理坐标集、金属度 / 粗糙度通道拆分及 MASK 透明裁剪。
- Editor 负责导入与元数据生成，Runtime 复用只读资产加载逻辑；导出时整理场景依赖、相对路径与运行所需文件。

### C# 脚本与 Editor / Runtime 分离

- 嵌入 **Mono**，提供 C# 脚本实例、生命周期调用、字段访问、字段序列化及 C++ / C# 绑定。
- 编辑器监听脚本变化并重新编译、重建脚本上下文；编译失败时保留当前场景，运行预览使用独立的 Runtime World。
- 主线程通过任务队列向渲染线程提交场景变化；RenderScene 保有渲染数据，不直接持有逻辑 World 引用。
- 独立 Runtime 读取项目配置、启动场景与脚本程序集，不依赖 Editor UI；Editor 可导出运行目录及宿主依赖。

## 目录结构

```text
engine/
  src/Core/          应用生命周期、线程任务、反射与序列化
  src/Platform/      SDL 窗口、输入、文件系统
  src/Function/
    RHI/             图形接口与 OpenGL / Vulkan 后端
    RenderGraph/     渲染图编译、状态跟踪与资源池
    Render/          场景同步、渲染管线、字体与各渲染 Pass
    Scene/           World、Entity、层级与变换
    Script/          Mono 脚本集成
    UI/              Widget、布局、交互与文本
  src/Resource/      资产类型、元数据与加载器
  script_core/       C# 侧引擎 API
editor/              编辑器面板、Docking、导入与项目会话
runtime/             独立运行宿主与发布模板
parser/              基于 libclang 的反射代码生成工具
engine_tests/        单元、集成与 GPU 测试
sandbox/             示例项目配置与原始模型素材
3rdparty/            第三方源码、子模块及部分预编译依赖
```

## 构建与运行

### 获取依赖

在已克隆的仓库根目录执行。项目包含 Git 子模块和 Git LFS 管理的二进制依赖，两者都需要拉取：

```sh
git lfs install
git submodule update --init --recursive
git lfs pull
```

### Windows x64

需要 Visual Studio 2022 的 C++ 桌面开发工具、CMake、Git LFS 和 vcpkg。安装支持所选图形后端的显卡驱动；当前代码创建 OpenGL 4.6 / Vulkan 1.4 上下文。

在 PowerShell 中设置本机 vcpkg 路径后构建：

```powershell
$env:VCPKG_ROOT = "C:/path/to/vcpkg"
cmake --preset windows-vs2022
cmake --build --preset windows-debug
ctest --preset windows-debug

Set-Location build/bin/editor/Debug
./editor.exe --opengl
# 或：./editor.exe --vulkan
```

vcpkg manifest 声明 Windows 的 FreeType、ICU、shaderc、SPIRV-Cross 和 Vulkan Loader 依赖。仓库内置官方 Windows x64 Mono SDK 压缩包，CMake 自动解压并部署运行库；无需单独安装 Mono。C# 编译使用构建时找到的 `csc`，通常由 Visual Studio 的 Roslyn 提供。

### Linux

需要支持 C++23 的编译器和标准库、CMake、Mono 标准库 / `csc`，以及 SDL、OpenGL / Vulkan 所需的开发环境。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure

cd build/bin/editor
./editor --opengl
```

## 后续方向

- 实现环境光 / IBL 和间接光照。
- Inspector 实现通用属性编辑和 Undo / Redo 工作流。
- 物理、动画和音频系统。

## 演示素材与第三方声明

引擎代码、第三方库与示例素材的来源分别管理；各第三方库的许可见其目录或上游仓库。

- 截图中的 [Sponza Palace](https://sketchfab.com/3d-models/sponza-palace-3ee33c1ba0784f91bad6384c7c0e77ed)：作者 [abhayexe](https://sketchfab.com/abhayexe)，源文件声明采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。截图为模型在本引擎中的导入与渲染展示。
- 仓库内置 Lantern 模型的来源与许可说明见 [SOURCE.txt](sandbox/assets/models/lantern/SOURCE.txt)。
