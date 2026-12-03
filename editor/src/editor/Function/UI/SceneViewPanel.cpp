#include "editor/Function/UI/SceneViewPanel.h"
#include "editor/Function/UI/EditorTheme.h"
#include "Function/Scene/SceneCamera.h"
#include "Function/RenderGraph/RenderGraphUtils.h"
#include "Function/UI/StyledBox.h"
#include "Function/UI/StyledText.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/Panel.h"
#include "Platform/Input/Input.h"
#include "Function/RHI/RHI.h"
#include "Function/Render/Renderer.h"
#include "Function/Scene/Components.h"
#include "Resource/AssetManager.h"
#include "Resource/MeshAsset.h"

namespace Zafkiel
{
SceneViewPanel::SceneViewPanel() = default;
SceneViewPanel::~SceneViewPanel() = default;

void SceneViewPanel::Construct(std::function<void(vec2)> onPick, std::function<void(const mat4 &)> onTransform,
                               std::function<void(uint64, RenderSceneHandle, uint32)> completed)
{
    onPickComplete = MoveTemp(completed);
    camera.SetPerspective(45.0f, 0.3f, 1000.0f);
    camera.SetPosition(vec3(5, 10, 15));
    camera.SetLookAtDir(vec3(0, 0, -1));
    viewport = CreateWidget<TransformGizmo>(MoveTemp(onPick),
        [this] { return selectedTransform; },
        [this, action = MoveTemp(onTransform)](const mat4 &matrix) {
            selectedTransform = matrix;
            if (action) action(matrix);
        }, [this] { return displayView; }, [this] { return displayProjection; });
    viewport->SetFlipTextureY(true);
    auto box = CreateWidget<StyledBox>(EditorStyleNames::SceneViewport);
    box->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[viewport]);
    viewportBox = box;
    auto toolbar = CreateWidget<Panel>();
    toolbar->SetLayoutRule(LayoutRule::Horizontal)->SetPadding({.left = 6, .right = 6, .top = 4, .bottom = 4})
        ->SetSpace({.horizontal = 6});
    auto addMode = [&](const char *label, bool unlit) {
        auto button = CreateWidget<StyledButton>(ButtonClickMethod::DownAndUp, nullptr, EditorStyleNames::ToolbarButton);
        button->SetContent(SingleWidgetSlot()[CreateWidget<StyledText>(label, EditorStyleNames::PanelText)]);
        button->SetOnClicked([this, unlit] { SetUnlitPreview(unlit); return Reply::Handled(); });
        toolbar->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[button]);
    };
    addMode("光照", false);
    addMode("基础色（无光照）", true);
    auto layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Vertical);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[toolbar]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)[viewportBox]);
    sceneContent = layout;
    placeholder = CreateWidget<StyledText>("请从文件面板打开场景", EditorStyleNames::Placeholder);
    SetHasScene(false);
}

void SceneViewPanel::SetHasScene(bool value)
{
    hasScene = value;
    InvalidatePicking();
    selectedTransform.reset();
    if (value) SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[sceneContent]);
    else SetContent(SingleWidgetSlot().SetHorizontalAlignmentRule(HorizontalAlignmentRule::Center)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[placeholder]);
    camera.MarkCut();
}

void SceneViewPanel::InitializeCamera(World &world)
{
    camera.SetMoveSpeed(10.0f);
    UUID previous{0};
    (void)UpdateSceneMainCamera(world, camera, previous, 640, 360);
}

bool SceneViewPanel::FrameEntity(World &world, UUID id)
{
    if (!world.HasEntity(id)) return false;
    glm::vec3 minimum(std::numeric_limits<float>::max()), maximum(-std::numeric_limits<float>::max());
    bool hasBounds = false;
    std::vector<Entity> nodes{world.GetEntityByUUID(id)};
    for (size_t i = 0; i < nodes.size(); ++i)
    {
        const auto children = nodes[i].GetChildren();
        nodes.insert(nodes.end(), children.begin(), children.end());
        if (!nodes[i].HasComponent<MeshComponent>()) continue;
        auto asset = AssetManager::Instance().LoadAsset(nodes[i].GetComponent<MeshComponent>().mesh);
        if (!asset || asset->GetAssetType() != AssetType::Mesh) continue;
        const auto mesh = asset.As<MeshAsset>();
        for (uint32 corner = 0; corner < 8; ++corner)
        {
            const auto &lo = mesh->GetBoundsMin(), &hi = mesh->GetBoundsMax();
            const glm::vec3 point(world.GetWorldMatrix(nodes[i]) *
                vec4(corner & 1 ? hi.x : lo.x, corner & 2 ? hi.y : lo.y, corner & 4 ? hi.z : lo.z, 1));
            if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) continue;
            minimum = glm::min(minimum, point); maximum = glm::max(maximum, point);
            hasBounds = true;
        }
    }
    if (!hasBounds) minimum = maximum = glm::vec3(world.GetWorldMatrix(nodes.front()) * vec4(0, 0, 0, 1));
    const glm::vec3 center = (minimum + maximum) * 0.5f;
    const float radius = std::max(glm::length(maximum - minimum) * 0.5f, 0.5f);
    const auto size = viewport->GetPaintGeometry().size;
    const float aspect = size.x > 0 && size.y > 0 ? size.x / size.y : 1.0f;
    const float halfFov = std::min(glm::radians(45.0f) * 0.5f, std::atan(std::tan(glm::radians(45.0f) * 0.5f) * aspect));
    const float distance = radius / std::sin(halfFov) * 1.1f;
    const vec3 direction = glm::normalize(vec3(1, 0.5f, 1));
    camera.SetPerspective(45, std::max(radius * 0.001f, 0.01f), distance + radius * 4);
    camera.SetPosition(vec3(center) + direction * distance);
    camera.SetLookAtDir(-direction);
    camera.SetMoveSpeed(std::clamp(radius * 0.75f, 1.0f, 10000.0f));
    camera.MarkCut();
    return true;
}

void SceneViewPanel::Update(float timestep, std::optional<mat4> matrix)
{
    selectedTransform = matrix;
    if (hasScene && viewport->HasKeyboardFocus() && !viewport->IsManipulating() &&
        !Input::IsKeyDown(KeyCode::LCtrl) && !Input::IsKeyDown(KeyCode::RCtrl)) camera.Update(timestep);
}

void SceneViewPanel::CaptureFrame()
{
    EditorViewportPanel::CaptureFrame();
    frameUnlitPreview = unlitPreview;
    framePick = std::exchange(pendingPick, std::nullopt);
}

uint32 SceneViewPanel::GenerateDrawElements(WidgetGeometry geometry, DrawElementList &draws,
                                           WidgetGeometryList &geometries, uint32 layer)
{
    frameCamera.SetViewportSize(std::max(0.0f, geometry.size.x), std::max(0.0f, geometry.size.y));
    displayProjection = frameCamera.GetProjectionMatrix();
    displayView = frameCamera.GetViewMatrix();
    return CompoundWidget::GenerateDrawElements(geometry, draws, geometries, layer);
}

Ref<RHITexture> SceneViewPanel::RenderScene(RenderSceneHandle scene, bool visible)
{
    if (readbackScene != scene)
    {
        ReleaseRenderResources();
        readbackScene = scene;
    }
    // 即使标签已隐藏，也继续轮询此前提交的拾取，不阻塞 GPU。
    if (readback)
        for (auto &result : readback->PollCompleted())
            if (result.data.Size<uint8>() == sizeof(uint32))
                completedPicks.push_back({result.userToken, readbackScene, *result.data.Data<uint32>()});

    const auto size = viewport->GetPaintGeometry().size;
    if (!hasScene || !scene || !visible || size.x < 1 || size.y < 1) return nullptr;
    const auto width = static_cast<uint32>(size.x), height = static_cast<uint32>(size.y);
    frameCamera.SetViewportSize(width, height);
    SceneRenderOptions options;
    options.unlit = frameUnlitPreview;
    std::optional<SceneTextureReadback> request;
    if (framePick)
    {
        if (!readback) readback = CreateScope<RenderGraphTextureReadback>("EditorEntityPick");
        const vec2 uv(std::clamp(framePick->uv.x, 0.0f, 1.0f), std::clamp(framePick->uv.y, 0.0f, 1.0f));
        request = SceneTextureReadback{.destination = readback.get(),
            .region = {.textureX = std::min(uint32(uv.x * width), width - 1),
                       .textureY = std::min(uint32(uv.y * height), height - 1), .width = 1, .height = 1},
            .byteSize = sizeof(uint32), .userToken = framePick->token};
        options.readbacks = std::span(&*request, 1);
    }
    auto output = Renderer::Instance().RenderScene(scene, frameCamera, options);
    viewport->SetTexture(output.color);
    framePick.reset();
    return output.color;
}

void SceneViewPanel::OnSubmitted(RHISubmissionId submission)
{
    if (readback) readback->OnSubmitted(submission);
}

void SceneViewPanel::ProcessReadbacks()
{
    auto results = std::exchange(completedPicks, {});
    for (const auto &result : results)
        if (result.token == latestPickToken && onPickComplete)
            onPickComplete(result.token, result.scene, result.entity);
}

void SceneViewPanel::ReleaseRenderResources()
{
    viewport->SetTexture(nullptr);
    completedPicks.clear();
    readbackScene = 0;
    if (readback)
    {
        auto retired = std::shared_ptr<RenderGraphTextureReadback>(readback.release());
        GlobalRHICmdList->DeferRelease([retired] {});
    }
}
}
