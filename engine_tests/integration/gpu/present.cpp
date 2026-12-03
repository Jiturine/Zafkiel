#include "Function/Render/Passes/PresentPass.h"
#include "Function/Render/Renderer.h"
#include "Function/RenderGraph/RenderGraphUtils.h"

namespace Zafkiel::Tests
{

void ValidatePresentPassGPU()
{
    // 两行不同的颜色可同时检查全屏覆盖、采样和窗口展示方向。
    const uint8 pixels[] = {255, 0, 0, 255, 0, 255, 0, 255,
                           0, 0, 255, 255, 255, 255, 255, 255};
    const RHITextureDesc sourceDesc{.width = 2, .height = 2, .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
        .initialState = RHITextureState::ShaderReadGraphics()};
    const auto source = GlobalRHICmdList->CreateTexture(sourceDesc, Buffer(pixels));
    const RHITextureDesc targetDesc{.width = 2, .height = 2, .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::ColorAttachment | ImageUsageFlags::CopySource,
        .initialState = RHITextureState::Undefined()};
    PresentPass display(ImageFormat::RGBA8);
    RenderGraph graph;
    const auto input = graph.ImportTexture("DisplaySource", source,
        RHITextureState::ShaderReadGraphics(), RHITextureState::ShaderReadGraphics());
    const auto output = graph.CreateTexture("DisplayTarget", targetDesc);
    graph.AddPass("FullscreenDisplay", [=](auto &rg) {
        rg.Read(input, RenderGraphTextureUsage::ShaderResource);
        rg.Write(output, RenderGraphTextureUsage::RenderTarget);
    }, [&](auto &rg) { display.Render(rg.GetTexture(input), rg.GetTexture(output)); });
    RenderGraphTextureReadback readback("DisplayValidation");
    readback.EnqueueCopy(graph, output, {.width = 2, .height = 2}, sizeof(pixels));
    graph.Execute(*GlobalRHICmdList);
    const auto submitted = GlobalRHICmdList->Submit();
    readback.OnSubmitted(submitted.submission);
    GlobalRHI->WaitForSubmission(submitted.submission);
    const auto results = readback.PollCompleted();
    if (results.size() != 1) Log::Fatal("Fullscreen display readback did not complete");
    for (uint32 y = 0; y < 2; ++y)
        for (uint32 x = 0; x < 8; ++x)
        {
            const uint32 sourceY = GlobalRHI->GetAPI() == GraphicsAPI::Vulkan ? 1 - y : y;
            if (results[0].data.Data<uint8>()[y * 8 + x] != pixels[sourceY * 8 + x])
                Log::Fatal("Fullscreen display pixel orientation or color mismatch");
        }
    Log::Info("Fullscreen display GPU validation passed");
}

}
