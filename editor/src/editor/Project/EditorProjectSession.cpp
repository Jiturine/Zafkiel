#include "editor/Project/EditorProjectSession.h"
#include "editor/Project/ProjectManager.h"
#include "editor/Resource/EditorAssetManager.h"
#include "editor/Function/Scene/EditorSceneManager.h"
#include "editor/Function/Script/EditorScriptSession.h"
#include "Function/Scene/SceneCamera.h"
#include "Function/Script/MonoScriptLanguage.h"
#include "Function/Script/ScriptGlue.h"
#include "Resource/SceneAsset.h"
#include "editor/Project/ProjectExporter.h"
#include "Function/Scene/Components.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"

namespace Zafkiel
{
EditorProjectSession::EditorProjectSession(Path coreAssembly) : coreAssembly(MoveTemp(coreAssembly))
{
    ProjectManager::Init();
}

EditorProjectSession::~EditorProjectSession()
{
    CloseUnchecked();
    if (languageInitialized) MonoScriptLanguage::Destroy();
    ProjectManager::Destroy();
}

bool EditorProjectSession::HasScene() const
{
    return project && EditorSceneManager::Instance().HasEditorScene();
}

bool EditorProjectSession::IsRunning() const
{
    return project && EditorSceneManager::Instance().HasRuntimeScene();
}

World *EditorProjectSession::GetWorld() const
{
    return HasScene() ? &EditorSceneManager::Instance().GetActiveScene().GetWorld() : nullptr;
}

void EditorProjectSession::NotifyChanged(bool projectChanged)
{
    if (changed) changed(projectChanged);
}

bool EditorProjectSession::OpenProject(const Path &path)
{
    auto candidate = Project::Load(path);
    if (!candidate) { status = "无法打开项目配置"; return false; }
    if (project && project->GetConfigPath() == candidate->GetConfigPath()) return true;
    auto assets = CreateScope<EditorAssetManager>();
    if (!assets->RegisterAssets(candidate->GetAssetDirectory()))
    {
        status = "项目资产索引无效，保留当前项目";
        return false;
    }
    if (!ConfirmUnsaved()) return false;
    CloseUnchecked();
    project = candidate;
    ProjectManager::SetCurrentProject(project);
    EditorAssetManager::Install(MoveTemp(assets));
    EditorSceneManager::Init();
    status = "项目已打开，请从文件面板选择场景";
    if (!project->GetScriptAssembly().empty())
    {
        if (!languageInitialized) { MonoScriptLanguage::Init(true); languageInitialized = true; }
        scripts = CreateScope<EditorScriptSession>(EditorSceneManager::Instance(), MonoScriptLanguage::Instance(),
            project->GetAssetDirectory() / "scripts", project->GetLibraryDirectory(), coreAssembly,
            project->GetScriptAssembly());
        if (!scripts->Initialize()) status = "脚本编译失败，请修正脚本后重试";
        std::error_code error;
        if (std::filesystem::is_directory(project->GetAssetDirectory() / "scripts", error)) scripts->WatchScriptFiles();
    }
    NotifyChanged(true);
    return true;
}

bool EditorProjectSession::HasUnsavedChanges() const
{
    return HasScene() && EditorSceneManager::Instance().GetEditorScene().Serialize() != savedSnapshot;
}

bool EditorProjectSession::ConfirmUnsaved()
{
    if (!HasUnsavedChanges()) return true;
    const auto decision = confirmUnsaved ? confirmUnsaved() : UnsavedDecision::Cancel;
    if (decision == UnsavedDecision::Cancel) return false;
    if (decision == UnsavedDecision::Discard) return true;
    if (IsRunning()) StopRuntime();
    return SaveScene();
}

bool EditorProjectSession::CloseProject()
{
    if (!ConfirmUnsaved()) return false;
    CloseUnchecked();
    return true;
}

void EditorProjectSession::CloseUnchecked()
{
    if (!project) return;
    StopRuntime();
    if (beforeSceneChange) beforeSceneChange();
    if (beforeProjectClose) beforeProjectClose();
    if (scripts) scripts->StopWatching();
    // 先结束会话协调器；World 和 SceneManager 仍持有上下文，最后随 World 一起释放。
    scripts = nullptr;
    EditorSceneManager::Destroy();
    EditorAssetManager::Destroy();
    project = nullptr;
    ProjectManager::SetCurrentProject(nullptr);
    savedSnapshot.clear();
    status.clear();
    NotifyChanged(true);
}

bool EditorProjectSession::OpenScene(AssetHandle handle)
{
    if (!project) return false;
    auto &scenes = EditorSceneManager::Instance();
    if (HasScene() && !IsRunning() && scenes.GetEditorSceneHandle() == handle) return true;
    auto asset = EditorAssetManager::Instance().GetAsset(handle);
    if (!asset || asset->GetAssetType() != AssetType::Scene) { status = "所选资产不是场景"; return false; }
    Scope<Scene> candidate;
    try { candidate = asset.As<SceneAsset>()->LoadScene(scenes.GetScriptContext()); }
    catch (const YAML::Exception &error) { Log::Error("Cannot open scene: {}", error.what()); }
    if (!candidate) { status = "场景加载失败，保留当前场景"; return false; }
    if (!ConfirmUnsaved()) return false;
    StopRuntime();
    if (beforeSceneChange) beforeSceneChange();
    scenes.ReplaceEditorScene(MoveTemp(candidate), handle);
    savedSnapshot = scenes.GetEditorScene().Serialize();
    status = "场景已打开";
    NotifyChanged(false);
    return true;
}

bool EditorProjectSession::CreateScene(const Path &directory)
{
    if (!project || IsRunning()) { status = "请在编辑模式下打开项目后新建场景"; return false; }
    auto &assets = EditorAssetManager::Instance();
    std::error_code error;
    const auto root = assets.GetAssetDirectory();
    const auto folder = std::filesystem::weakly_canonical(root / directory, error);
    const auto relativeFolder = folder.lexically_relative(root);
    if (directory.is_absolute() || error || relativeFolder.empty() || *relativeFolder.begin() == ".." ||
        !std::filesystem::is_directory(folder, error) || error)
    { status = "新场景必须位于项目资源目录内的现有文件夹中"; return false; }

    Path file, relative, metadataFile;
    for (uint32 index = 0;; ++index)
    {
        file = folder / (index == 0 ? "NewScene.zaf" : std::format("NewScene {}.zaf", index));
        relative = file.lexically_relative(root);
        metadataFile = file.string() + ".meta";
        const bool fileExists = std::filesystem::exists(file, error);
        if (error) { status = "无法读取新场景的目标目录"; return false; }
        const bool metadataExists = std::filesystem::exists(metadataFile, error);
        if (error) { status = "无法读取新场景的目标目录"; return false; }
        const bool occupied = fileExists || metadataExists || assets.GetRegisteredAsset(relative) != AssetHandle{0};
        if (!occupied) break;
    }
    if (!ConfirmUnsaved()) return false;
    auto &scenes = EditorSceneManager::Instance();
    auto candidate = CreateScope<Scene>("{}", scenes.GetScriptContext());
    CameraComponent camera;
    camera.isMainCamera = true;
    candidate->GetWorld().SpawnEntity(TransformComponent{vec3(0, 0, 5)}, TagComponent{"Main Camera"}, camera);
    LightComponent light;
    light.direction = glm::normalize(vec3(-1, -1, -1));
    candidate->GetWorld().SpawnEntity(TransformComponent{}, TagComponent{"Directional Light"}, light);
    const auto snapshot = candidate->Serialize();
    const AssetHandle handle{};
    const auto metadata = CreateRef<FileAssetMetadata>(handle, AssetType::Scene, relative);
    if (!FileSystem::SaveTextAtomic(file, snapshot)) { status = "新场景保存失败"; return false; }
    if (!FileSystem::SaveTextAtomic(metadataFile, CreateAssetMetadataSerializer(AssetType::Scene)->Serialize(metadata)) ||
        !assets.RegisterAsset(relative.string() + ".meta"))
    {
        std::filesystem::remove(metadataFile, error);
        std::filesystem::remove(file, error);
        status = "新场景资源登记失败";
        return false;
    }
    if (beforeSceneChange) beforeSceneChange();
    scenes.ReplaceEditorScene(MoveTemp(candidate), handle);
    savedSnapshot = snapshot;
    status = "已新建场景：" + relative.generic_string();
    NotifyChanged(false);
    return true;
}

bool EditorProjectSession::SaveScene()
{
    if (!HasScene() || IsRunning()) return false;
    if (!EditorSceneManager::Instance().SaveScene()) { status = "场景保存失败"; return false; }
    savedSnapshot = EditorSceneManager::Instance().GetEditorScene().Serialize();
    status = "场景已保存";
    return true;
}

bool EditorProjectSession::SetStartScene(AssetHandle scene)
{
    if (!project || IsRunning()) return false;
    const auto metadata = EditorAssetManager::Instance().GetAssetMetadata(scene);
    if (!metadata || metadata->type != AssetType::Scene) return false;
    const auto previous = project->GetStartScene();
    project->SetStartScene(scene);
    if (!project->Save()) { project->SetStartScene(previous); status = "启动场景设置保存失败"; return false; }
    status = "已设置项目启动场景";
    return true;
}

bool EditorProjectSession::ImportModel(const Path &source, const Path &destination, ShaderFamily family)
{
    if (!project || IsRunning()) return false;
    const auto handle = EditorAssetManager::Instance().ImportModelFile(source, destination, family);
    const bool success = static_cast<uint64>(handle) != 0;
    status = success ? "模型导入完成：" + source.filename().string() : "模型导入失败，请检查文件、依赖或重名的生成目录";
    return success;
}

UUID EditorProjectSession::InstantiateModel(AssetHandle model, UUID parent)
{
    if (!HasScene() || IsRunning()) return UUID{0};
    auto *world = GetWorld();
    if (parent != UUID{0} && !world->HasEntity(parent)) return UUID{0};
    Entity entity = world->InstantiateModel(model);
    if (!entity) { status = "模型实例化失败，请检查模型及其依赖资源"; return UUID{0}; }
    if (parent != UUID{0}) entity.SetParent(world->GetEntityByUUID(parent), ReparentMode::KeepLocal);
    status = "模型已添加到场景";
    return entity.GetUUID();
}

bool EditorProjectSession::DeleteEntity(UUID id)
{
    if (!HasScene() || IsRunning() || !GetWorld()->HasEntity(id)) return false;
    auto &world = *GetWorld();
    // World::DestroyEntity deliberately preserves children; an editor delete
    // removes the complete subtree, including all meshes of an imported model.
    std::vector<Entity> subtree{world.GetEntityByUUID(id)};
    for (size_t index = 0; index < subtree.size(); ++index)
    {
        auto children = subtree[index].GetChildren();
        subtree.insert(subtree.end(), children.begin(), children.end());
    }
    for (auto it = subtree.rbegin(); it != subtree.rend(); ++it) world.DestroyEntity(*it);
    status = "已删除节点及其子节点";
    return true;
}

bool EditorProjectSession::Export(const Path &destination, const Path &runtimeTemplate, GraphicsAPI api)
{
    if (!project || IsRunning() || !ConfirmUnsaved()) return false;
    if (scripts)
    {
        const bool dirty = HasUnsavedChanges();
        if (beforeSceneChange) beforeSceneChange();
        const bool compiled = scripts->ReloadEditorScripts();
        if (compiled && !dirty && HasScene()) savedSnapshot = EditorSceneManager::Instance().GetEditorScene().Serialize();
        NotifyChanged(false);
        if (!compiled) { status = "脚本编译失败，未导出项目"; return false; }
    }
    return ExportProject(*project, runtimeTemplate, destination, api, status);
}

bool EditorProjectSession::StartRuntime()
{
    if (!HasScene() || IsRunning()) return false;
    const bool wasDirty = HasUnsavedChanges();
    if (beforeSceneChange) beforeSceneChange();
    if (scripts && !scripts->ReloadEditorScripts())
    {
        status = "脚本编译失败，未启动场景";
        NotifyChanged(false);
        return false;
    }
    if (!wasDirty) savedSnapshot = EditorSceneManager::Instance().GetEditorScene().Serialize();
    auto &scenes = EditorSceneManager::Instance();
    bool started = true;
    if (scripts) started = scripts->StartRuntime();
    else
    {
        scenes.SetRuntimeScene(CreateScope<Scene>(scenes.GetEditorScene().Serialize()));
        scenes.GetActiveScene().GetWorld().GetScriptSystem().OnStart();
    }
    Camera probe;
    UUID cameraEntity{0};
    const auto cameraStatus = started ? UpdateSceneMainCamera(*GetWorld(), probe, cameraEntity, 1, 1)
                                      : MainCameraStatus::Invalid;
    if (!started || cameraStatus != MainCameraStatus::Ready)
    {
        StopRuntime();
        status = started ? DescribeMainCameraStatus(cameraStatus) : "启动场景失败";
        NotifyChanged(false);
        return false;
    }
    status = "场景运行中";
    NotifyChanged(false);
    return true;
}

void EditorProjectSession::StopRuntime()
{
    if (!IsRunning()) return;
    if (beforeSceneChange) beforeSceneChange();
    auto &scenes = EditorSceneManager::Instance();
    if (scripts) scripts->StopRuntime();
    else
    {
        scenes.GetActiveScene().GetWorld().GetScriptSystem().OnStop();
        scenes.ClearRuntimeScene();
    }
    status = "场景已停止";
    NotifyChanged(false);
}

void EditorProjectSession::Update(float timestep, bool gameInputEnabled)
{
    if (!project) return;
    if (IsRunning())
    {
        ScriptGlue::SetInputEnabled(gameInputEnabled);
        if (scripts) scripts->UpdateRuntime(timestep);
        else GetWorld()->GetScriptSystem().OnUpdate(timestep);
        ScriptGlue::SetInputEnabled(true);
    }
    else if (scripts && scripts->HasPendingChanges())
    {
        const bool wasDirty = HasUnsavedChanges();
        if (beforeSceneChange) beforeSceneChange();
        const bool reloaded = scripts->PollScriptChanges();
        if (reloaded && !wasDirty && HasScene()) savedSnapshot = EditorSceneManager::Instance().GetEditorScene().Serialize();
        status = reloaded ? "脚本已重新加载" : "脚本编译失败，保留原场景";
        NotifyChanged(false);
    }
}
}
