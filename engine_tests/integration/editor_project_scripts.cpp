#include "editor/Project/EditorProjectSession.h"
#include "editor/Function/Scene/EditorSceneManager.h"
#include "Function/Script/ScriptGlue.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "Platform/Input/Input.h"
#include "EngineReflGenerate.h"
#include "editor/Function/UI/InspectorPanel.h"
#include <mono/metadata/mono-gc.h>

using namespace Zafkiel;

namespace
{
std::string ProbeCode(int amount)
{
    return R"cs(using Zafkiel;
public enum ProbeMode : byte { Off = 1, On = 200 }
public enum SignedMode : long { Negative = -2, Positive = 3 }
public enum HugeMode : ulong { High = 0xffffffffffffffffUL }
public class ProbeBase : Script {
    public int inherited = 9;
    private int secret = 13;
    protected int protectedValue = 14;
    internal int internalValue = 15;
}
public class SessionProbe : ProbeBase {
    public int updates = 0;
    public string message = "你好，Inspector";
    public string empty = "";
    public string absent = null;
    public char letter = '汉';
    public sbyte signedByte = -12;
    public readonly int frozen = 17;
    public const int Constant = 21;
    public static int global = 23;
    [System.NonSerialized] public int transient = 31;
    public ProbeMode mode = ProbeMode.On;
    public SignedMode signedMode = SignedMode.Negative;
    public HugeMode hugeMode = HugeMode.High;
    public int[] numbers = new int[] { 3, 5, 8 };
    public string[] words = new string[] { "中文", null, "" };
    public ProbeMode[] modes = new ProbeMode[] { ProbeMode.Off, ProbeMode.On };
    public Vector3[] points = new Vector3[] { new Vector3 {x=1, y=2, z=3} };
    public Entity target = new Entity(987);
    public Entity[] targets = new Entity[] { new Entity(42), null };
    public Quaternion orientation = new Quaternion {x=0, y=0, z=0, w=1};
    public object unsupported = new object();
    void OnUpdate(float dt) {
        updates++;
        if (Input.IsKeyDown(KeyCode.W)) { var p = Position; p.x += )cs" + std::to_string(amount) + R"cs(; Position = p; }
    }
})cs";
}

bool ValidateFields(const Ref<ScriptInstance> &script)
{
#define EXPECT_FIELD(expression) if (!(expression)) { Log::Error("Script field validation failed at line {}", __LINE__); return false; }
    const auto fields = script->GetFields();
    auto field = [&](std::string_view name) -> const ScriptFieldInfo & {
        const auto found = std::ranges::find(fields, name, &ScriptFieldInfo::name);
        if (found != fields.end()) return *found;
        Log::Error("Missing script field metadata: {}", name);
        static const ScriptFieldInfo missing;
        return missing;
    };
    EXPECT_FIELD(field("message").type == ScriptFieldType::String);
    EXPECT_FIELD(field("numbers").elementType == ScriptFieldType::Int32);
    EXPECT_FIELD(field("mode").enumItems.size() == 2);
    EXPECT_FIELD(field("secret").access == ScriptFieldAccess::Private);
    EXPECT_FIELD(field("protectedValue").access == ScriptFieldAccess::Protected);
    EXPECT_FIELD(field("internalValue").access == ScriptFieldAccess::Internal);
    EXPECT_FIELD(field("global").isStatic && !field("global").IsSerializable());
    EXPECT_FIELD(field("frozen").isReadOnly && field("frozen").IsVisible());
    EXPECT_FIELD(field("Constant").isConst);
    EXPECT_FIELD(field("transient").isNotSerialized && !field("transient").IsSerializable());
    EXPECT_FIELD(field("unsupported").type == ScriptFieldType::Unknown);
    EXPECT_FIELD(script->GetFieldValue("inherited") == ScriptValue(int32_t(9)));
    EXPECT_FIELD(script->GetFieldValue("letter") == ScriptValue(u'汉'));
    EXPECT_FIELD(script->GetFieldValue("signedByte") == ScriptValue(int8_t(-12)));
    EXPECT_FIELD(std::get<ScriptEntityReference>(script->GetFieldValue("target")).uuid == UUID{987});
    EXPECT_FIELD(std::get<ScriptEnumValue>(script->GetFieldValue("mode")).name == "On");
    EXPECT_FIELD(std::get<ScriptEnumValue>(script->GetFieldValue("signedMode")).value == static_cast<uint64>(-2));
    EXPECT_FIELD(std::get<ScriptEnumValue>(script->GetFieldValue("hugeMode")).value == UINT64_MAX);
    EXPECT_FIELD(script->SetFieldValue("message", std::string("汉字\0尾部", 13)));
    EXPECT_FIELD(script->SetFieldValue("letter", u'界'));
    EXPECT_FIELD(script->SetFieldValue("target", ScriptEntityReference{UUID{42}}));
    EXPECT_FIELD(script->SetFieldValue("global", int32_t(99)));
    EXPECT_FIELD(script->GetFieldValue("global") == ScriptValue(int32_t(99)));
    EXPECT_FIELD(!script->SetFieldValue("frozen", int32_t(1)));
    EXPECT_FIELD(!script->SetFieldValue("Constant", int32_t(1)));
    EXPECT_FIELD(!script->SetFieldValue("updates", float(5)));
    EXPECT_FIELD(!script->SetFieldValue("mode", int32_t(1)));
    EXPECT_FIELD(!script->SetFieldValue("mode", ScriptEnumValue{256, {}}));
    EXPECT_FIELD(script->SetFieldValue("mode", ScriptEnumValue{1, {}}));
    EXPECT_FIELD(script->SetFieldValue("numbers", std::vector<ScriptValue>{int32_t(8), int32_t(13)}));
    EXPECT_FIELD(!script->SetFieldValue("numbers", std::vector<ScriptValue>{std::string("wrong")}));
    auto numbers = std::get<std::vector<ScriptValue>>(script->GetFieldValue("numbers"));
    EXPECT_FIELD(numbers.size() == 2 && numbers[1] == ScriptValue(int32_t(13)));
    EXPECT_FIELD(script->SetFieldValue("targets", std::vector<ScriptValue>{ScriptEntityReference{UUID{987}}, ScriptValue{}}));
    mono_gc_collect(mono_gc_max_generation());
    EXPECT_FIELD(script->GetFieldValue("letter") == ScriptValue(u'界'));
    EXPECT_FIELD(script->GetFieldValue("message") == ScriptValue(std::string("汉字\0尾部", 13)));
    const auto words = std::get<std::vector<ScriptValue>>(script->GetFieldValue("words"));
    EXPECT_FIELD(words.size() == 3 && std::get<std::string>(words[0]) == "中文");
    EXPECT_FIELD(std::holds_alternative<std::monostate>(words[1]));
    EXPECT_FIELD(std::get<std::string>(words[2]).empty());
#undef EXPECT_FIELD
    return true;
}

bool PrepareProject(const Path &root, int amount)
{
    std::filesystem::create_directories(root / "assets/scripts");
    if (!FileSystem::SaveTextAtomic(root / "assets/scripts/Probe.cs", ProbeCode(amount))) return false;
    Scene scene("{}");
    auto entity = scene.GetWorld().SpawnEntityWithUUID(UUID{42});
    entity.AddComponent(TransformComponent{});
    CameraComponent camera;
    camera.isMainCamera = true;
    entity.AddComponent(MoveTemp(camera));
    if (!FileSystem::SaveTextAtomic(root / "assets/main.zaf", scene.Serialize())) return false;
    const auto metadata = CreateRef<FileAssetMetadata>(AssetHandle{1}, AssetType::Scene, std::vector<AssetHandle>{}, "main.zaf");
    if (!FileSystem::SaveTextAtomic(root / "assets/main.zaf.meta", CreateAssetMetadataSerializer(AssetType::Scene)->Serialize(metadata))) return false;
    ProjectConfig config;
    config.name = "Script workflow fixture";
    config.startScene = AssetHandle{1};
    config.scriptAssembly = "library/Game.dll";
    return Project(config, root / "project.yaml").Save();
}

bool Validate(const Path &root, const Path &core)
{
    EditorProjectSession session(core);
    session.confirmUnsaved = [] { return UnsavedDecision::Discard; };
    auto open = [&](const Path &project) {
        if (!session.OpenProject(project / "project.yaml") || session.HasScene() || !session.OpenScene(AssetHandle{1})) return false;
        const auto entity = session.GetWorld()->GetEntityByUUID(UUID{42});
        return session.GetWorld()->GetScriptSystem().AddScript(entity, "SessionProbe") && session.SaveScene();
    };
    if (!open(root / "one")) return false;
    {
        const auto script = session.GetWorld()->GetScriptSystem().GetScript(UUID{42}, "SessionProbe");
        if (!ValidateFields(script) || !session.SaveScene()) return false;
        auto inspector = CreateWidget<InspectorPanel>();
        inspector->SetSelection(UUID{42});
        inspector->Update(session.GetWorld());
        const auto &sections = inspector->GetSections();
        const auto section = std::ranges::find(sections, "SessionProbe（脚本）", &InspectorSection::name);
        if (section == sections.end()) return false;
        if (std::ranges::find(section->properties, "secret", &InspectorProperty::name) != section->properties.end() ||
            std::ranges::find(section->properties, "global", &InspectorProperty::name) != section->properties.end()) return false;
        if (std::ranges::find(section->properties, "frozen（只读）", &InspectorProperty::name) == section->properties.end()) return false;
    }
    if (!session.StartRuntime()) return false;
    // Script reload rebuilds the editor World; compare the two live Worlds,
    // since the allocator can reuse the old editor World's address for Play.
    if (session.GetWorld() == &EditorSceneManager::Instance().GetEditorScene().GetWorld()) return false;
    {
        const auto restored = session.GetWorld()->GetScriptSystem().GetScript(UUID{42}, "SessionProbe");
        if (restored->GetFieldValue("letter") != ScriptValue(u'界') ||
            std::get<ScriptEntityReference>(restored->GetFieldValue("target")).uuid != UUID{42} ||
            restored->GetFieldValue("message") != ScriptValue(std::string("汉字\0尾部", 13)) ||
            restored->GetFieldValue("global") != ScriptValue(int32_t(23))) return false;
    }
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_W;
    Input::ProcessEvent(key);
    session.Update(0.1f, false);
    if (session.GetWorld()->GetEntityByUUID(UUID{42}).GetComponent<TransformComponent>().position.x != 0) return false;
    session.Update(0.1f, true);
    if (session.GetWorld()->GetEntityByUUID(UUID{42}).GetComponent<TransformComponent>().position.x != 1) return false;
    auto script = session.GetWorld()->GetScriptSystem().GetScript(UUID{42}, "SessionProbe");
    if (!script || script->GetFieldValue("updates") != ScriptValue(int32_t(2))) return false;
    script = nullptr;
    session.StopRuntime();
    // 启动前会重建编辑 World，不能继续使用启动前的 World 指针。
    if (session.GetWorld()->GetEntityByUUID(UUID{42}).GetComponent<TransformComponent>().position.x != 0) return false;
    if (!FileSystem::SaveTextAtomic(root / "one/assets/scripts/Probe.cs", "invalid C#")) return false;
    auto *unchanged = session.GetWorld();
    if (session.StartRuntime() || session.IsRunning() || session.GetWorld() != unchanged) return false;
    if (!FileSystem::SaveTextAtomic(root / "one/assets/scripts/Probe.cs", ProbeCode(1))) return false;
    if (!session.StartRuntime()) return false;
    session.StopRuntime();
    // 相同句柄、UUID 和脚本类名切换到另一项目，不能复用旧上下文或旧 World。
    if (!open(root / "two") || !session.StartRuntime()) return false;
    session.Update(0.1f, true);
    if (session.GetWorld()->GetEntityByUUID(UUID{42}).GetComponent<TransformComponent>().position.x != 2) return false;
    session.StopRuntime();
    key.type = SDL_EVENT_KEY_UP;
    Input::ProcessEvent(key);
    return session.CloseProject();
}
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    Reflection::RegisterEngine();
    ScriptGlue::RegisterComponents();
    const auto root = std::filesystem::temp_directory_path() /
        ("zafkiel-project scripts $(true)-" + std::to_string(static_cast<uint64>(UUID{})));
    const bool passed = PrepareProject(root / "one", 1) && PrepareProject(root / "two", 2) && Validate(root, Path(argv[1]));
    std::error_code error;
    std::filesystem::remove_all(root, error);
    if (passed) Log::Info("Editor project script workflow passed: input focus, isolated play, compile failure, restart and project switch");
    else Log::Error("Editor project script workflow failed");
    return passed ? 0 : 1;
}
