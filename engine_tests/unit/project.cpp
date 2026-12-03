#include <catch2/catch_test_macros.hpp>
#include "Core/Project/Project.h"
#include "Core/Application/Application.h"
#include "EngineReflGenerate.h"

using namespace Zafkiel;

namespace
{
struct Fixture
{
    Path root = std::filesystem::temp_directory_path() /
        ("zafkiel-project-" + std::to_string(static_cast<uint64>(UUID{})));
    Fixture() { Reflection::RegisterEngine(); std::filesystem::create_directories(root); }
    ~Fixture() { std::error_code error; std::filesystem::remove_all(root, error); }
};
}

TEST_CASE("Project resolves paths relative to its configuration and preserves startup asset handles")
{
    Fixture fixture;
    ProjectConfig config;
    config.name = "Portable project";
    config.startScene = AssetHandle{123};
    config.scriptAssembly = "library/Game.dll";
    Project original(config, fixture.root / "project.yaml");
    REQUIRE(original.Save());
    const auto loaded = Project::Load(fixture.root / "project.yaml");
    REQUIRE(loaded);
    REQUIRE(loaded->GetStartScene() == AssetHandle{123});
    REQUIRE(loaded->GetAssetDirectory() == fixture.root / "assets");
    REQUIRE(loaded->GetScriptAssembly() == fixture.root / "library/Game.dll");
    REQUIRE(FileSystem::ReadText(loaded->GetConfigPath()).find(fixture.root.string()) == std::string::npos);
    loaded->SetStartScene(AssetHandle{456});
    REQUIRE(loaded->Save());
    REQUIRE(Project::Load(loaded->GetConfigPath())->GetStartScene() == AssetHandle{456});
}

TEST_CASE("Project loading preserves defaults and reports invalid configuration without throwing")
{
    Fixture fixture;
    const auto file = fixture.root / "project.yaml";
    REQUIRE(FileSystem::SaveTextAtomic(file, "name: Minimal"));
    auto project = Project::Load(file);
    REQUIRE(project);
    REQUIRE(project->GetScriptAssembly().empty());
    REQUIRE(project->GetConfig().windowWidth == 1280);
    REQUIRE(project->GetStartScene() == AssetHandle{0});
    REQUIRE(FileSystem::SaveTextAtomic(file, "name: Broken\nstartScene: scenes/main.zaf"));
    REQUIRE_FALSE(Project::Load(file));
    REQUIRE(FileSystem::SaveTextAtomic(file, "name: Broken\nwindowWidth: 0"));
    REQUIRE_FALSE(Project::Load(file));
    REQUIRE(FileSystem::SaveTextAtomic(file, "name: ["));
    REQUIRE_FALSE(Project::Load(file));
    REQUIRE_FALSE(Project::Load(fixture.root / "missing.yaml"));
    REQUIRE_FALSE(FileSystem::SaveTextAtomic(file / "child.yaml", "invalid target"));
    REQUIRE(FileSystem::ReadText(file) == "name: [");
}

TEST_CASE("Application preserves initialization failure and still detaches layers")
{
    struct FailedLayer final : Layer
    {
        int &updates, &detaches;
        FailedLayer(int &updates, int &detaches) : Layer("failed"), updates(updates), detaches(detaches) {}
        void OnAttach() override { Application::Instance().Exit(7); }
        void OnUpdate(float) override { ++updates; }
        void OnDetach() override { ++detaches; }
    };
    int updates = 0, detaches = 0;
    auto &app = Application::Instance();
    app.PushLayer(CreateRef<FailedLayer>(updates, detaches));
    app.Run();
    REQUIRE(updates == 0);
    REQUIRE(detaches == 1);
    REQUIRE(app.GetExitCode() == 7);
    REQUIRE(app.layers.empty());
}
