#include "Function/Render/RenderTarget.h"
#include "Function/Render/Renderer.h"
#include "Function/RenderGraph/RenderGraphUtils.h"
namespace Zafkiel::Tests
{
namespace
{
struct RetentionProbe final : RHIResource
{
    bool &destroyed;
    RetentionProbe(bool &flag) : RHIResource(RHIResourceType::Texture), destroyed(flag)
    {
    }
    ~RetentionProbe() override
    {
        destroyed = true;
    }
};
} // 匿名命名空间
void ValidateTextureViewsGPU()
{
    bool destroyed = false;
    auto probe = CreateRef<RetentionProbe>(destroyed);
    GlobalRHICmdList->RetainForSubmission(probe);
    probe = nullptr;
    if (destroyed)
        Log::Fatal("Recorded resource released before submission");
    auto result = GlobalRHICmdList->Submit();
    GlobalRHI->WaitForSubmission(result.submission);
    GlobalRHICmdList->CollectCompletedResources();
    if (!destroyed)
        Log::Fatal("Completed submission did not release retained resources");

    RenderTarget target;
    RHITextureDesc desc{.width = 16,
                        .height = 16,
                        .format = ImageFormat::R32F,
                        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Storage |
                                  ImageUsageFlags::Upload | ImageUsageFlags::CopySource |
                                  ImageUsageFlags::ColorAttachment,
                        .initialState = RHITextureState::ShaderReadCompute(),
                        .mipLevels = 5,
                        .arrayLayers = 12,
                        .dimension = TextureDimension::TextureCube};
    if (!target.Update(desc) || target.Update(desc))
        Log::Fatal("RenderTarget description reuse failed");
    const RHITextureViewDesc sourceDesc{.subresources = {2, 1, 7, 1}};
    auto source = target.GetView(sourceDesc);
    if (source != target.GetView(sourceDesc))
        Log::Fatal("RenderTarget view cache failed");
    std::array<float, 16> pixels;
    for (uint32 i = 0; i < 16; ++i)
        pixels[i] = float(i);
    GlobalRHICmdList->UpdateTexture2D(source.get(), {.width = 4, .height = 4}, Buffer(pixels));
    auto shader = GlobalRHI->CreateComputeShader("test_assets/shaders/TextureViewReduceCS.glsl");
    auto pipeline = GlobalRHI->CreateComputePipeline({.shader = shader.get()});
    RenderGraphTextureReadback readback("TextureView.Reduce");
    {
        RenderGraph graph;
        auto root = graph.ImportTexture("Cube", target.GetTexture(), RHITextureState::ShaderReadCompute(),
                                        RHITextureState::ShaderReadCompute());
        auto imported = graph.ImportTexture("ExistingView", source, RHITextureState::ShaderReadCompute(),
                                            RHITextureState::ShaderReadCompute());
        auto parent = graph.CreateTextureView(
            root, {.dimension = TextureDimension::Texture2DArray, .subresources = {1, 4, 6, 6}});
        auto input = graph.CreateTextureView(parent, {.subresources = {1, 1, 1, 1}});
        auto output = graph.CreateTextureView(root, {.subresources = {3, 1, 7, 1}});
        graph.AddPass(
            "ReduceDifferentMips",
            [=](auto &g) {
                g.Read(input, RenderGraphTextureUsage::ShaderResourceCompute);
                g.Write(output, RenderGraphTextureUsage::UnorderedAccess);
            },
            [=](auto &g) {
                GlobalRHICmdList->BindComputePipeline(pipeline.get());
                pipeline->SetTexture("uSource", g.GetTexture(input));
                pipeline->SetStorageTexture("uOutput", g.GetTexture(output));
                GlobalRHICmdList->Dispatch(1);
            });
        readback.EnqueueCopy(graph, output, {.width = 2, .height = 2}, 16, 1);
        readback.EnqueueCopy(graph, imported, {.width = 4, .height = 4}, 64, 2);
        graph.Execute(*GlobalRHICmdList);
    } // 在命令提交之前销毁图并替换纹理存储，验证资源保活。
    source = nullptr;
    desc.width = desc.height = 32;
    if (!target.Update(desc))
        Log::Fatal("RenderTarget recreation failed");
    result = GlobalRHICmdList->Submit();
    readback.OnSubmitted(result.submission);
    GlobalRHI->WaitForSubmission(result.submission);
    auto data = readback.PollCompleted();
    const std::array<float, 4> expected{5, 7, 13, 15};
    if (data.size() != 2)
        Log::Fatal("TextureView readback incomplete");
    for (uint32 i = 0; i < 4; ++i)
        if (data[0].data.Data<float>()[i] != expected[i])
            Log::Fatal("Nested RG mip/layer reduction failed");
    for (uint32 i = 0; i < 16; ++i)
        if (data[1].data.Data<float>()[i] != pixels[i])
            Log::Fatal("Root/view dependency changed the source mip");

    // 作为渲染附件的视图必须写入选定的 mip 和立方体面；
    // 导出的临时视图必须在图销毁后继续保留底层存储。
    Ref<RHITexture> extracted;
    RenderGraphResourcePool extractionPool;
    {
        RenderGraph graph;
        auto root = graph.CreateTexture("ExtractedCube", desc);
        auto face = graph.CreateTextureView(root, {.subresources = {2, 1, 8, 1}});
        graph.AddPass(
            "ClearFace",
            [=](auto &g) {
                g.Write(face, RenderGraphTextureUsage::RenderTarget);
                g.Export(face, RHITextureState::ShaderReadCompute());
            },
            [=](auto &g) {
                RHIRenderPassInfo info{
                    .colorAttachments = {{.texture = g.GetTexture(face),
                                          .clearValue = {.floatValue = 0.25f},
                                          .initialState = RHITextureState::ColorAttachmentWrite(),
                                          .finalState = RHITextureState::ColorAttachmentWrite()}}};
                GlobalRHICmdList->BeginRenderPass(info);
                GlobalRHICmdList->EndRenderPass();
            });
        graph.Execute(*GlobalRHICmdList, &extractionPool);
        extracted = graph.GetExportedTexture(face);
        if (extractionPool.GetTextureCount() != 0 || extracted->GetWidth() != 8 ||
            extracted->GetOwnerTexture()->GetWidth() != 32)
            Log::Fatal("Exported view lost its owning allocation or entered the transient pool");
    }
    {
        RenderGraph graph;
        auto face = graph.ImportTexture("ExtractedFace", extracted, RHITextureState::ShaderReadCompute(),
                                        RHITextureState::ShaderReadCompute());
        readback.EnqueueCopy(graph, face, {.width = 1, .height = 1}, 4);
        graph.Execute(*GlobalRHICmdList);
    }
    result = GlobalRHICmdList->Submit();
    readback.OnSubmitted(result.submission);
    GlobalRHI->WaitForSubmission(result.submission);
    data = readback.PollCompleted();
    if (data.size() != 1 || *data[0].data.Data<float>() != 0.25f)
        Log::Fatal("Rendered cube attachment view/export readback failed");

    RenderGraphResourcePool pool;
    const auto copyShader = GlobalRHI->CreateComputeShader("test_assets/shaders/TextureViewCopyCS.glsl");
    const auto copyPipeline = GlobalRHI->CreateComputePipeline({.shader = copyShader.get()});
    auto upload =
        GlobalRHICmdList->CreateTexture({.width = 4,
                                         .height = 4,
                                         .format = ImageFormat::R32F,
                                         .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
                                         .initialState = RHITextureState::ShaderReadCompute()},
                                        Buffer(pixels));
    desc.width = desc.height = 16;
    desc.mipLevels = 3;
    desc.arrayLayers = 6;
    desc.initialState = RHITextureState::Undefined();
    for (uint32 face = 0; face < 2; ++face)
    {
        RenderGraph graph;
        auto root = graph.CreateTexture("PooledCube", desc);
        auto output = graph.CreateTextureView(root, {.subresources = {2, 1, face, 1}});
        auto input = graph.ImportTexture("Upload", upload, RHITextureState::ShaderReadCompute(),
                                         RHITextureState::ShaderReadCompute());
        graph.AddPass(
            "WriteFace",
            [=](auto &g) {
                g.Read(input, RenderGraphTextureUsage::ShaderResourceCompute);
                g.Write(output, RenderGraphTextureUsage::UnorderedAccess);
            },
            [=](auto &g) {
                GlobalRHICmdList->BindComputePipeline(copyPipeline.get());
                copyPipeline->SetTexture("uSource", g.GetTexture(input));
                copyPipeline->SetStorageTexture("uOutput", g.GetTexture(output));
                GlobalRHICmdList->Dispatch(1);
            });
        readback.EnqueueCopy(graph, output, {.width = 4, .height = 4}, 64);
        graph.Execute(*GlobalRHICmdList, &pool);
        result = GlobalRHICmdList->Submit();
        readback.OnSubmitted(result.submission);
        pool.OnSubmitted(result.submission, GlobalRHI->GetCompletedSubmission());
        GlobalRHI->WaitForSubmission(result.submission);
        data = readback.PollCompleted();
        if (data.size() != 1)
            Log::Fatal("Pooled texture readback incomplete");
        for (uint32 i = 0; i < 16; ++i)
            if (data[0].data.Data<float>()[i] != pixels[i])
                Log::Fatal("Pooled subresource state reuse failed");
    }
    if (pool.GetTextureCount() != 1)
        Log::Fatal("Identical pooled cube storage was not reused");
    // 即使尺寸和格式相同，纹理类型、mip 数量或数组层数不同也不能复用同一存储。
    auto a = pool.AcquireTexture(desc, *GlobalRHICmdList);
    pool.ReleaseTexture(a.texture, a.states);
    auto different = desc;
    different.dimension = TextureDimension::Texture2DArray;
    auto b = pool.AcquireTexture(different, *GlobalRHICmdList);
    pool.ReleaseTexture(b.texture, b.states);
    different = desc;
    different.mipLevels = 4;
    auto c = pool.AcquireTexture(different, *GlobalRHICmdList);
    pool.ReleaseTexture(c.texture, c.states);
    different = desc;
    different.arrayLayers = 12;
    auto d = pool.AcquireTexture(different, *GlobalRHICmdList);
    pool.ReleaseTexture(d.texture, d.states);
    if (pool.GetTextureCount() != 4)
        Log::Fatal("Texture pool ignores dimension/mip/layer distinctions");
    result = GlobalRHICmdList->Submit();
    GlobalRHI->WaitForSubmission(result.submission);
    Log::Info("RenderTarget/RG nested views/subresource pooling/submission retention GPU validation passed");
}
}
