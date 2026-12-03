#include "Function/Render/Renderer.h"
#include "Function/RenderGraph/RenderGraphUtils.h"
#include "Core/Async/TaskGraph.h"
#include "Core/Async/Fence.h"
#include <glm/gtc/packing.hpp>

namespace Zafkiel::Tests
{
void WithFixtureAssets(const std::function<void()> &body);

namespace
{
void ValidateRendererFrameGPU()
{
    auto &renderer = Renderer::Instance();
    renderer.BeginFrame();
    const auto before = GlobalRHI->GetLastSubmittedSubmission();
    Ref<RHITexture> extracted;
    std::weak_ptr<int> retainedCallback;
    bool executed = false;
    {
        RenderGraph graph;
        const auto root =
            graph.CreateTexture("Renderer.ExtractedStorage",
                                {.width = 8,
                                 .height = 8,
                                 .format = ImageFormat::R32F,
                                 .usages = ImageUsageFlags::Sampled | ImageUsageFlags::ColorAttachment |
                                           ImageUsageFlags::CopySource,
                                 .mipLevels = 3,
                                 .arrayLayers = 2,
                                 .dimension = TextureDimension::Texture2DArray});
        const auto view = graph.CreateTextureView(root, {.subresources = {1, 1, 1, 1}});
        graph.Export(view, RHITextureState::TransferSource());
        auto callbackLifetime = std::make_shared<int>(0);
        retainedCallback = callbackLifetime;
        graph.AddPass(
            "Renderer.ClearExportedView",
            [view](RenderGraph &rg) { rg.Write(view, RenderGraphTextureUsage::RenderTarget); },
            [view, callbackLifetime, &executed](RenderGraph &rg) {
                ++*callbackLifetime;
                executed = true;
                RHIRenderPassInfo info{
                    .colorAttachments = {{.texture = rg.GetTexture(view),
                                          .clearValue = {.floatValue = 0.5f},
                                          .initialState = RHITextureState::ColorAttachmentWrite(),
                                          .finalState = RHITextureState::ColorAttachmentWrite()}}};
                rg.GetCommandList().BeginRenderPass(info);
                rg.GetCommandList().EndRenderPass();
            });
        callbackLifetime.reset();
        // 图独立编译和执行，ExecuteGraph 只录制，EndFrame 才提交。
        graph.Compile();
        if (executed || retainedCallback.expired())
            Log::Fatal("Renderer executed or destroyed the graph before ExecuteGraph");
        renderer.ExecuteGraph(graph);
        if (!executed)
            Log::Fatal("Renderer did not record the independent graph");
        extracted = graph.GetExportedTexture(view);
    }
    if (!retainedCallback.expired() || !extracted || extracted->GetWidth() != 4 ||
        extracted->GetOwnerTexture()->GetWidth() != 8)
        Log::Fatal("Independent graph did not release callbacks or preserve exported view storage");

    // 同一帧内跨图使用非零 mip/layer 视图，不提交，也不等待生产者。
    RenderGraph nextGraph;
    const auto imported =
        nextGraph.ImportTexture("Renderer.ExtractedView", extracted, RHITextureState::TransferSource(),
                                RHITextureState::TransferSource());
    RenderGraphTextureReadback readback("Renderer.FrameLifecycle");
    readback.EnqueueCopy(nextGraph, imported, {.width = 1, .height = 1}, sizeof(float));
    renderer.ExecuteGraph(nextGraph);
    if (GlobalRHI->GetLastSubmittedSubmission() != before)
        Log::Fatal("Independent graphs unexpectedly submitted GPU commands");
    const auto submitted = renderer.EndFrame();
    readback.OnSubmitted(submitted.submission);

    // 空帧也应正常结束，并且不能残留前一张图的 Pass。
    renderer.BeginFrame();
    const auto emptySubmission = renderer.EndFrame();
    if (!submitted.submission || emptySubmission.submission < submitted.submission)
        Log::Fatal("Renderer frame submissions did not preserve queue ordering");

    // 仅测试读回结果时阻塞；Renderer::EndFrame 本身不等待 GPU。
    GlobalRHI->WaitForSubmission(submitted.submission);
    const auto pixels = readback.PollCompleted();
    if (pixels.size() != 1 || *pixels.front().data.Data<float>() != 0.5f)
        Log::Fatal("Renderer exported view did not survive frame graph destruction");
    Log::Info(
        "Renderer independent graphs/shared submission/exported view/empty-frame GPU validation passed");
}
} // 匿名命名空间

// 从主线程调用，验证公开场景生命周期接口是否按入队顺序执行。
void ValidateSceneRendererGPU()
{
    auto &renderer = Renderer::Instance();
    auto scene = renderer.RegisterScene();
    RenderSceneUpdate update;
    // 让可见物体排序在原先 500 个对象的上限之后，验证不再被错误跳过。
    // 其他投影物体位于两个相机上方，不应影响拾取测试位置。
    update.upserts.push_back({0, EntityID(7), mat4(1), AssetHandle(1), AssetHandle(2), UUID(9000)});
    for (uint32 i = 0; i < 510; ++i)
        update.upserts.push_back({0, EntityID(8), glm::translate(mat4(1), glm::vec3(0, 1000 + i, 0)),
                                  AssetHandle(1), AssetHandle(2), UUID(i + 1)});
    auto replacementScene = renderer.RegisterScene();
    auto replacementUpdate = update;
    replacementUpdate.upserts.front().entityID = EntityID(9);
    renderer.EnqueueSceneUpdate(scene, MoveTemp(update));
    renderer.EnqueueSceneUpdate(replacementScene, MoveTemp(replacementUpdate));
    const auto maskedScene = renderer.RegisterScene();
    RenderSceneUpdate maskedUpdate;
    maskedUpdate.upserts.push_back({0, EntityID(42), mat4(1), AssetHandle(1), AssetHandle(3), UUID(42)});
    renderer.EnqueueSceneUpdate(maskedScene, MoveTemp(maskedUpdate));
    Camera a, b;
    a.SetPerspective(55, 0.1f, 100);
    a.SetLookAtDir(vec3(0, 0, -1));
    b.SetPerspective(55, 0.1f, 100);
    b.SetLookAtDir(vec3(1, 0, 0));
    Fence done;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [&] {
        WithFixtureAssets([&] {
            ValidateRendererFrameGPU();
            RenderGraphTextureReadback readback("Renderer.Views");
            for (uint32 frame = 0; frame < 8; ++frame)
            {
                renderer.BeginFrame();
                a.SetViewportSize(frame == 2 ? 16u : 32u, 16);
                b.SetViewportSize(a.GetViewportWidth(), a.GetViewportHeight());
                if (frame == 1)
                    b.MarkCut();
                if (frame == 4)
                    a.MarkCut();
                auto hidden = a;
                hidden.SetViewportSize(0, 0);
                if (renderer.RenderScene(scene, hidden).color)
                    Log::Fatal("Zero-sized view was not skipped");
                const auto activeScene = frame < 6 ? scene : replacementScene;
                const Camera snapshotA = a, snapshotB = b;
                const RHITextureToBufferCopyRegion center{.textureX = a.GetViewportWidth() / 2,
                                                          .textureY = a.GetViewportHeight() / 2,
                                                          .width = 1,
                                                          .height = 1};
                const SceneTextureReadback firstCopies[] = {
                    {SceneRenderOutput::EntityID, &readback, center, sizeof(uint32), 3},
                    {SceneRenderOutput::Motion, &readback, center, 4 * sizeof(uint16), 5}};
                const SceneTextureReadback secondCopies[] = {
                    {SceneRenderOutput::EntityID, &readback, center, sizeof(uint32), 4}};
                auto first = renderer.RenderScene(
                    activeScene, snapshotA,
                    {.exportOutputs = frame == 0 ? SceneRenderOutput::Motion : SceneRenderOutput::None,
                     .readbacks = firstCopies});
                auto second = renderer.RenderScene(activeScene, snapshotB, {.readbacks = secondCopies});
                if (first.entityID || first.depth || second.entityID || second.depth || second.motion ||
                    bool(first.motion) != (frame == 0))
                    Log::Fatal("Scene pipeline exported unrequested intermediate textures");
                if (snapshotA.GetProjectionMatrix() != a.GetProjectionMatrix() ||
                    snapshotB.GetProjectionMatrix() != b.GetProjectionMatrix() ||
                    snapshotA.GetViewMatrix() != a.GetViewMatrix() ||
                    snapshotB.GetViewMatrix() != b.GetViewMatrix())
                    Log::Fatal("Rendering mutated the logical Camera with temporal data");
                // 两个场景图均已销毁；消费者图只能通过真实纹理与约定状态衔接。
                RenderGraph graph;
                const auto import = [&](const Ref<RHITexture> &texture) {
                    return graph.ImportTexture("SceneOutput", texture, RHITextureState::ShaderReadGraphics(),
                                               RHITextureState::ShaderReadGraphics());
                };
                readback.EnqueueCopy(graph, import(first.color), {.width = 1, .height = 1}, 4, 1);
                readback.EnqueueCopy(graph, import(second.color), {.width = 1, .height = 1}, 4, 2);
                // 不提供 HDR 或其他效果资源，基础直接光仍应照亮几何，空白视图保持黑色。
                readback.EnqueueCopy(graph, import(first.color), center, 4, 9);
                readback.EnqueueCopy(graph, import(second.color), center, 4, 10);
                if (first.motion)
                    readback.EnqueueCopy(graph, import(first.motion), center, 4 * sizeof(uint16), 6);
                if (frame == 7)
                {
                    // 同一相机同一帧观察另一个场景，应延续各自历史而不是互相覆盖。
                    const SceneTextureReadback otherCopies[] = {
                        {SceneRenderOutput::EntityID, &readback, center, sizeof(uint32), 7},
                        {SceneRenderOutput::Motion, &readback, center, 4 * sizeof(uint16), 8}};
                    const auto other = renderer.RenderScene(scene, snapshotA, {.readbacks = otherCopies});
                    if (other.color == first.color)
                        Log::Fatal("Different scenes shared a camera output target");
                }
                renderer.ExecuteGraph(graph);
                auto submitted = renderer.EndFrame();
                readback.OnSubmitted(submitted.submission);
                GlobalRHI->WaitForSubmission(submitted.submission);
                auto pixels = readback.PollCompleted();
                if (pixels.size() != (frame == 0 ? 8u : frame == 7 ? 9u : 7u))
                    Log::Fatal("Renderer multi-view output readback failed");
                std::sort(pixels.begin(), pixels.end(), [](const auto &left, const auto &right) {
                    return left.userToken < right.userToken;
                });
                if (*pixels[2].data.Data<uint32>() != (frame < 6 ? 7u : 9u) ||
                    *pixels[3].data.Data<uint32>() != uint32(entt::null))
                    Log::Fatal("Renderer views mixed camera uniforms or picking IDs");
                const auto *lit = pixels[pixels.size() - 2].data.Data<uint8>();
                const auto *background = pixels.back().data.Data<uint8>();
                if (uint32(lit[0]) + lit[1] + lit[2] == 0 || lit[3] != 255 ||
                    background[0] || background[1] || background[2] || background[3] != 255)
                    Log::Fatal("Basic deferred lighting/background failed without an environment HDR");
                // 快照需延续同一相机的历史；另一相机跳切不能影响它，重置后也只能失效一次。
                const bool expectedHistory = frame == 1 || frame == 5 || frame == 7;
                const float historyValid = glm::unpackHalf2x16(uint32(pixels[4].data.Data<uint16>()[3])).x;
                if ((historyValid > 0.5f) != expectedHistory)
                    Log::Fatal("Camera history was lost, shared or not invalidated correctly at frame {}",
                               frame);
                if (frame == 0 &&
                    std::memcmp(pixels[4].data.Data<uint8>(), pixels[5].data.Data<uint8>(), 8) != 0)
                    Log::Fatal("Exported motion texture was recycled before the consumer graph used it");
                if (frame == 7 && (*pixels[5].data.Data<uint32>() != 7u ||
                                   glm::unpackHalf2x16(uint32(pixels[6].data.Data<uint16>()[3])).x < 0.5f))
                    Log::Fatal("Same-camera scene histories were not independent");
            }
            // Alpha-discarded fragments must neither hide objects in picking nor populate albedo.
            renderer.BeginFrame();
            const RHITextureToBufferCopyRegion center{.textureX = 16, .textureY = 8, .width = 1, .height = 1};
            RenderGraphTextureReadback maskReadback("Renderer.AlphaMask");
            const SceneTextureReadback copies[] = {
                {SceneRenderOutput::EntityID, &maskReadback, center, 4, 1},
                {SceneRenderOutput::Albedo, &maskReadback, center, 4, 3}};
            const auto masked = renderer.RenderScene(maskedScene, a,
                {.exportOutputs = SceneRenderOutput::Albedo, .readbacks = copies});
            if (!masked.albedo) Log::Fatal("Requested albedo preview was not exported");
            const auto submission = renderer.EndFrame().submission;
            maskReadback.OnSubmitted(submission);
            GlobalRHI->WaitForSubmission(submission);
            auto pixels = maskReadback.PollCompleted();
            std::sort(pixels.begin(), pixels.end(), [](const auto &l, const auto &r) { return l.userToken < r.userToken; });
            if (pixels.size() != 2 || *pixels[0].data.Data<uint32>() != uint32(entt::null) ||
                pixels[1].data.Data<uint8>()[0] != 0)
                Log::Fatal("Alpha-masked surface wrote picking or albedo");
        });
        done.Signal();
    });
    done.Wait();
    renderer.ReleaseCamera(a);
    renderer.ReleaseCamera(b);
    renderer.UnregisterScene(scene);
    renderer.UnregisterScene(replacementScene);
    renderer.UnregisterScene(maskedScene);
    Log::Info("Renderer camera snapshots/independent histories/cuts/resize/scene lifecycle GPU validation passed");
}
}
