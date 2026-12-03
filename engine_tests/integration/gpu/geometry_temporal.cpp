#include "temporal_diagnostics.h"
#include "Function/Render/Passes/GeometryPass.h"
#include "Function/Render/Passes/ShadowPass.h"
#include "Function/Render/Renderer.h"
#include "Resource/AssetManager.h"
#include "Resource/MeshAsset.h"
#include "Resource/MaterialAsset.h"
#include "Function/RenderGraph/RenderGraphUtils.h"

namespace Zafkiel::Tests
{
void ValidateShadowProjection(const RenderFrameData &, const Zafkiel::ShadowPass &);
namespace
{
// 所有资产都在内存中创建；GPU 测试不导入或修改用户项目。
class FixtureAssets final : public AssetManager
{
  public:
    FixtureAssets()
    {
        previous = instancePtr;
        instancePtr = this;
        std::vector<MeshVertex> vertices(3);
        vertices[0].position=vec3(-0.8f,-0.7f,-2);
        vertices[1].position=vec3(0.8f,-0.7f,-2);
        vertices[2].position=vec3(0,0.8f,-2);
        for (auto &vertex : vertices) { vertex.normal=vec3(0,0,1); vertex.tangent=vec4(1,0,0,1); }
        mesh=CreateRef<MeshAsset>(AssetHandle{1},std::move(vertices),std::vector<uint32>{0,1,2});
        material=CreateRef<MaterialAsset>(AssetHandle{2},"GPU fixture",ShaderFamily::PBR);
        masked=CreateRef<MaterialAsset>(AssetHandle{3},"Masked GPU fixture",ShaderFamily::PBR);
        masked->GetParameters().emplace("BaseColorFactor", MaterialAssetParameter(MaterialAssetParameterType::Vec4, vec4(1, 1, 1, 0)));
        masked->GetParameters().emplace("SurfaceFactors", MaterialAssetParameter(MaterialAssetParameterType::Vec4, vec4(0, 1, 0.5f, 1)));
    }
    ~FixtureAssets() override { instancePtr=previous; }
    Ref<Asset> GetAsset(AssetHandle h) override { return uint64(h)==1 ? Ref<Asset>(mesh) : uint64(h)==2 ? Ref<Asset>(material) : uint64(h)==3 ? Ref<Asset>(masked) : nullptr; }
    Ref<Asset> LoadAsset(AssetHandle h) override { return GetAsset(h); }
    Ref<AssetMetadata> GetAssetMetadata(AssetHandle) override { return nullptr; }
    bool IsAssetValid(AssetHandle h) const override { return uint64(h)>=1 && uint64(h)<=3; }
    bool IsAssetLoaded(AssetHandle h) const override { return IsAssetValid(h); }
  private:
    AssetManager *previous=nullptr;
    Ref<MeshAsset> mesh;
    Ref<MaterialAsset> material, masked;
};
}

void WithFixtureAssets(const std::function<void()> &body)
{
    FixtureAssets assets;
    body();
}

void ValidateGeometryTemporalGPU()
{
    FixtureAssets assets;
    GeometryPass geometry;
    Zafkiel::ShadowPass shadow;
    TemporalAAPass taa;
    TemporalDiagnostics diagnostics;
    constexpr uint32 width=64,height=48;
    Camera camera;
    camera.SetPerspective(55, 0.1f, 100);
    camera.SetLookAtDir(vec3(0, 0, -1));
    camera.SetViewportSize(width, height);
    const auto descs=GeometryPass::GetTargetDescs(width,height);
    auto *globalBlock=static_cast<ShaderReflection::UniformBlock *>(geometry.vertexShader->GetResourceTable().GetResourceType("GlobalUBO"));
    auto *objectBlock=static_cast<ShaderReflection::UniformBlock *>(geometry.vertexShader->GetResourceTable().GetResourceType("MeshObjectUBO"));
    UniformBufferContent global(globalBlock);
    auto objects=GlobalRHI->CreateDynamicUniformBufferContent(1,objectBlock);
    const auto copyShader = GlobalRHI->CreateComputeShader("test_assets/shaders/TextureViewCopyCS.glsl");
    const auto copyPipeline = GlobalRHI->CreateComputePipeline({.shader = copyShader.get()});
    for (uint32 frameIndex=0;frameIndex<28;++frameIndex)
    {
        RenderFrameData frame;
        camera.SetPosition(vec3(frameIndex>=24?0.05f:0,0,0));
        frame.cameraPos=camera.GetPosition();
        frame.viewMatrix=camera.GetViewMatrix();
        frame.projectionMatrix=camera.GetProjectionMatrix();
        frame.renderables.push_back({0,EntityID(7),glm::translate(mat4(1),glm::vec3(frameIndex>=24?0.1f:0,0,0)),AssetHandle{1},AssetHandle{frameIndex == 27 ? 3u : 2u}});
        taa.BeginFrame(frame,camera);
        global.SetParameter("viewPos",frame.cameraPos,ShaderFundamentalType::Float3);
        global.SetParameter("viewMatrix",frame.viewMatrix,ShaderFundamentalType::Mat4);
        global.SetParameter("projectionMatrix",frame.projectionMatrix,ShaderFundamentalType::Mat4);
        global.SetParameter("viewProjectionMatrix",frame.projectionMatrix*frame.viewMatrix,ShaderFundamentalType::Mat4);
        global.SetParameter("previousViewProjectionMatrix",taa.PreviousViewProjection(),ShaderFundamentalType::Mat4);
        global.SetParameter("previousViewMatrix",taa.PreviousView(),ShaderFundamentalType::Mat4);
        const auto &object=frame.renderables.front();
        objects->SetParameter(0,"modelMatrix",object.modelMatrix,ShaderFundamentalType::Mat4);
        objects->SetParameter(0,"entityID",uint32(object.entityID),ShaderFundamentalType::UInt);
        objects->SetParameter(0,"previousModelMatrix",taa.PreviousModel(object),ShaderFundamentalType::Mat4);
        objects->SetParameter(0,"previousTransformValid",uint32(taa.HasPreviousModel(object)),ShaderFundamentalType::UInt);
        auto upload=[](Buffer data) { return GlobalRHICmdList->CreateBuffer({.size=data.Size<uint8>(),
            .usages=BufferUsageFlags::UniformBuffer|BufferUsageFlags::CPUAccessible|BufferUsageFlags::Dynamic},data.Data<void>()); };
        auto globalBuffer=upload(global.GetData()),objectBuffer=upload(objects->GetData());
        GlobalRHICmdList->SetStaticUniformBuffer("uGlobal",globalBuffer.get());
        GlobalRHICmdList->SetStaticUniformBuffer("uMeshObject",objectBuffer.get());
        geometry.PrepareResources(frame);
        RenderGraph graph;
        RenderGraphTextureHandle position,normal,albedo,metalness,roughness,entityID,depth,motion;
        graph.AddPass("Fixture.Geometry",[&](RenderGraph &b) {
            auto color=[&](const char *name,const RHITextureDesc &desc) { auto h=b.CreateTexture(name,desc); b.Write(h,RenderGraphTextureUsage::RenderTarget); return h; };
            position=color("Position",descs.position); normal=color("Normal",descs.normal); albedo=color("Albedo",descs.albedo);
            metalness=color("Metalness",descs.metalness); roughness=color("Roughness",descs.roughness);
            entityID=color("EntityID",descs.entityID); motion=color("Motion",descs.motion);
            depth=b.CreateTexture("Depth",descs.depth); b.Write(depth,RenderGraphTextureUsage::DepthStencilWrite);
        },[&](RenderGraph &c) {
            geometry.Render(frame,{c.GetTexture(position),c.GetTexture(normal),c.GetTexture(albedo),c.GetTexture(metalness),
                c.GetTexture(roughness),c.GetTexture(entityID),c.GetTexture(depth),c.GetTexture(motion)});
        });
        RenderGraphTextureHandle shadowDepth;
        graph.AddPass("Fixture.Shadow",[&](RenderGraph &b) {
            shadowDepth=b.CreateTexture("Shadow",Zafkiel::ShadowPass::GetTargetDesc());
            b.Write(shadowDepth,RenderGraphTextureUsage::DepthStencilWrite); b.SetSideEffect();
        },[&](RenderGraph &c) { shadow.Render(frame,c.GetTexture(shadowDepth)); });
        // 位置纹理为 RGBA16F，可提供随位置变化的 HDR 信号，用于时序渲染检查。
        auto resolved=taa.AddPass(graph,position,position,motion,globalBuffer.get());
        RenderGraphTextureReadback alphaShadow("Fixture.AlphaShadow");
        if (frameIndex < 26) diagnostics.Queue(graph,motion,position,entityID,position,resolved,width,height,frameIndex);
        else
        {
            const auto desc = Zafkiel::ShadowPass::GetTargetDesc();
            // RHI does not expose depth-to-buffer copies; sample depth into a float color texture.
            const auto sampled = graph.CreateTexture("SampledShadow", {.width = desc.width, .height = desc.height,
                .format = ImageFormat::R32F, .usages = ImageUsageFlags::Storage | ImageUsageFlags::CopySource});
            graph.AddPass("SampleShadow", [&](RenderGraph &g) {
                g.Read(shadowDepth, RenderGraphTextureUsage::ShaderResourceCompute);
                g.Write(sampled, RenderGraphTextureUsage::UnorderedAccess);
            }, [=](RenderGraph &g) {
                GlobalRHICmdList->BindComputePipeline(copyPipeline.get());
                copyPipeline->SetTexture("uSource", g.GetTexture(shadowDepth));
                copyPipeline->SetStorageTexture("uOutput", g.GetTexture(sampled));
                GlobalRHICmdList->Dispatch((desc.width + 7) / 8, (desc.height + 7) / 8);
            });
            alphaShadow.EnqueueCopy(graph, sampled, {.width = desc.width, .height = desc.height},
                desc.width * desc.height * sizeof(float));
        }
        graph.Execute(*GlobalRHICmdList);
        const auto submission=GlobalRHICmdList->Submit().submission;
        GlobalRHI->WaitForSubmission(submission);
        if (frameIndex < 26) diagnostics.OnSubmitted(submission,frame,taa);
        else
        {
            alphaShadow.OnSubmitted(submission);
            const auto pixels = alphaShadow.PollCompleted();
            if (pixels.size() != 1) Log::Fatal("Alpha shadow readback failed");
            const auto &data = pixels.front().data;
            const auto minimum = *std::min_element(data.Data<float>(), data.Data<float>() + data.Size<float>());
            if ((minimum < 1.0f) != (frameIndex == 26))
                Log::Fatal("Opaque/masked surfaces did not populate/discard shadow depth correctly");
        }
        ValidateShadowProjection(frame,shadow);
        taa.OnSubmitted(submission);
        shadow.OnSubmitted(submission);
    }
    Log::Info("Geometry/Shadow/Motion/TAA integration passed: 26 temporal frames and opaque/masked shadow depth");
}
}
