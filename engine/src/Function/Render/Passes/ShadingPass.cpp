#include "Function/Render/Passes/ShadingPass.h"
#include "Function/Render/Passes/GeometryPass.h"
#include "Function/Render/Passes/ShadowPass.h"
#include "Function/Render/Renderer.h"

namespace Zafkiel
{

ShadingPass::ShadingPass(ShadowPass *shadowPass)
    : shadowPass(shadowPass)
{
    vertexShader = GlobalRHI->CreateVertexShader("assets/shaders/DeferredPBR_VS.glsl");
    fragmentShader = GlobalRHI->CreateFragmentShader("assets/shaders/DeferredPBR_FS.glsl");

    RHIGraphicsPipelineDesc pipelineDesc
    {
        .shaders = { vertexShader.get(), fragmentShader.get() },
        .primitiveTopology = PrimitiveTopology::Triangles,
        .cullMode = CullMode::None,
        .frontFace = FrontFace::CounterClockWise,
        .polygonMode = PolygonMode::Fill,
        .renderTargetDesc
        {
            .colorAttachmentDescs
            {
                {
                    .format = ImageFormat::RGBA16F,
                    .sampleCount = 1,
                }
            }
        }
    };
    pipeline = GlobalRHI->CreateGraphicsPipeline(pipelineDesc);

    const float vertices[] =
    {
        -1.0f, -1.0f, 0.0f, 0.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
        1.0f,  1.0f, 1.0f, 1.0f,
        1.0f, -1.0f, 1.0f, 0.0f
    };
    RHIBufferDesc vertexBufferDesc
    {
        .size = sizeof(vertices),
        .usages = BufferUsageFlags::VertexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static,
    };
    vertexBuffer = GlobalRHICmdList->CreateBuffer(vertexBufferDesc, vertices);

    const uint32 indices[] =
    {
        0, 1, 2,
        2, 3, 0
    };
    RHIBufferDesc indexBufferDesc
    {
        .size = sizeof(indices),
        .usages = BufferUsageFlags::IndexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static,
    };
    indexBuffer = GlobalRHICmdList->CreateBuffer(indexBufferDesc, indices);
}

RHITextureDesc ShadingPass::GetOutputDesc(uint32 width, uint32 height)
{
    return {
        .width = width, .height = height, .format = ImageFormat::RGBA16F,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::ColorAttachment,
        .initialState = RHITextureState::Undefined(),
        .wrap = TextureWrap::Clamp, .filter = TextureFilter::Nearest,
    };
}

void ShadingPass::Render(const ShadingPassResources &physical)
{
    RHIRenderPassInfo renderPassInfo
    {
        .colorAttachments
        {
        {
                .texture = physical.output,
                .clearValue = { .vec4Value = vec4(0, 0, 0, 1) },
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
        },
    };
    GlobalRHICmdList->BeginRenderPass(renderPassInfo);

    GlobalRHICmdList->BindGraphicsPipeline(pipeline.get());

    pipeline->SetUniformBuffer(ShaderStage::Fragment, "uShadow", shadowPass->GetUniformBuffer());

    pipeline->SetTexture(ShaderStage::Fragment, "uPosition", physical.position);
    pipeline->SetTexture(ShaderStage::Fragment, "uNormal", physical.normal);
    pipeline->SetTexture(ShaderStage::Fragment, "uAlbedo", physical.albedo);
    pipeline->SetTexture(ShaderStage::Fragment, "uMetalness", physical.metalness);
    pipeline->SetTexture(ShaderStage::Fragment, "uRoughness", physical.roughness);
    pipeline->SetTexture(ShaderStage::Fragment, "uShadowMap", physical.shadowMap);

    GlobalRHICmdList->DrawIndexed(vertexBuffer.get(), indexBuffer.get());

    GlobalRHICmdList->EndRenderPass();
}

}
