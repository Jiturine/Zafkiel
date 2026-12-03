#include "Function/Render/Passes/PostProcessingPass.h"
#include "Function/Render/Passes/ShadingPass.h"
#include "Function/Render/Renderer.h"

namespace Zafkiel
{


PostProcessingPass::PostProcessingPass()
{
    computeShader = GlobalRHI->CreateComputeShader("assets/shaders/PostProcessingCS.glsl");
    RHIComputePipelineDesc pipelineDesc{.shader = computeShader.get()};
    pipeline = GlobalRHI->CreateComputePipeline(pipelineDesc);
}

RHITextureDesc PostProcessingPass::GetOutputDesc(uint32 width, uint32 height)
{
    return {
        .width = width, .height = height, .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Storage,
        .initialState = RHITextureState::Undefined(),
        .wrap = TextureWrap::Clamp, .filter = TextureFilter::Nearest,
    };
}

void PostProcessingPass::Render(RHITexture *input, RHITexture *output)
{
    if (!input || !output) Log::Fatal("PostProcessingPass requires input and output textures");
    GlobalRHICmdList->BindComputePipeline(pipeline.get());
    pipeline->SetTexture("uScreenTexture", input);
    pipeline->SetStorageTexture("uOutputTexture", output);
    GlobalRHICmdList->Dispatch((output->GetDesc().width + 7) / 8,
                               (output->GetDesc().height + 7) / 8, 1);
}

}
