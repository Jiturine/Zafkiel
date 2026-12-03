#include "Function/Render/Passes/PresentPass.h"
#include "Function/RHI/RHI.h"

namespace Zafkiel
{

PresentPass::PresentPass(ImageFormat outputFormat)
{
    vertexShader = GlobalRHI->CreateVertexShader("assets/shaders/PresentVS.glsl");
    fragmentShader = GlobalRHI->CreateFragmentShader("assets/shaders/PresentFS.glsl");
    RHIGraphicsPipelineDesc desc{
        .shaders = {vertexShader.get(), fragmentShader.get()},
        .primitiveTopology = PrimitiveTopology::Triangles,
        .cullMode = CullMode::None,
        .polygonMode = PolygonMode::Fill,
        .depthTest = false,
        .renderTargetDesc = {.colorAttachmentDescs = {{.format = outputFormat}}},
    };
    pipeline = GlobalRHI->CreateGraphicsPipeline(desc);
    struct Vertex { vec2 position; vec2 uv; };
    Vertex triangle[] = {{{-1, -1}, {0, 0}}, {{3, -1}, {2, 0}}, {{-1, 3}, {0, 2}}};
    // Vulkan 的窗口视口向下。这里只纠正展示方向，不改变场景坐标和相机矩阵。
    if (GlobalRHI->GetAPI() == GraphicsAPI::Vulkan)
        for (auto &vertex : triangle) vertex.position.y = -vertex.position.y;
    const uint32 order[] = {0, 1, 2};
    vertices = GlobalRHICmdList->CreateBuffer({.size = sizeof(triangle),
        .usages = BufferUsageFlags::VertexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static}, triangle);
    indices = GlobalRHICmdList->CreateBuffer({.size = sizeof(order),
        .usages = BufferUsageFlags::IndexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static}, order);
}

void PresentPass::Render(RHITexture *sceneColor, RHITexture *backBuffer)
{
    RHIRenderPassInfo pass;
    pass.colorAttachments.push_back({.texture = backBuffer,
        .clearValue = {.vec4Value = vec4(0, 0, 0, 1)},
        .initialState = RHITextureState::ColorAttachmentWrite(),
        .finalState = RHITextureState::ColorAttachmentWrite()});
    GlobalRHICmdList->BeginRenderPass(pass);
    pipeline->SetTexture(ShaderStage::Fragment, "uSceneColor", sceneColor);
    GlobalRHICmdList->BindGraphicsPipeline(pipeline.get());
    GlobalRHICmdList->DrawIndexed(vertices.get(), indices.get(), 3);
    GlobalRHICmdList->EndRenderPass();
}

}
