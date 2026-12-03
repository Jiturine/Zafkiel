#pragma once
#include "Function/Render/Camera.h"
#include "Function/Render/RenderData.h"
#include "Function/RHI/SubmissionBufferPool.h"
#include "Function/RenderGraph/RenderGraph.h"

namespace Zafkiel
{
class TemporalAAPass
{
  public:
    TemporalAAPass();

    void BeginFrame(RenderFrameData &frame, const Camera &camera);

    mat4 PreviousModel(const Renderable &object) const;

    bool HasPreviousModel(const Renderable &object) const;

    const mat4 &PreviousViewProjection() const { return motionValid ? previous.viewProjection : current.viewProjection; }

    const mat4 &PreviousView() const { return motionValid ? previous.view : current.view; }

    RenderGraphTextureHandle AddPass(RenderGraph &graph, RenderGraphTextureHandle color,
        RenderGraphTextureHandle position, RenderGraphTextureHandle motion, RHIBuffer *globalUniform);

    void OnSubmitted(RHISubmissionId submission);

  private:
    struct HistoryEntry
    {
        Ref<RHITexture> texture;
        RHISubmissionId lastSubmission = 0;
        bool pending = false;
    };
    struct PreviousObject
    {
        mat4 matrix;
        AssetHandle mesh;
    };
    struct FrameHistory
    {
        mat4 view = mat4(1);
        mat4 projection = mat4(1);
        mat4 viewProjection = mat4(1);
        vec3 cameraPos = vec3(0);
        vec2 jitter = vec2(0);
        uint64 cameraCutRevision = 0;
        DirectionalLight light;
        std::unordered_map<uint64, PreviousObject> objects;
    };
    Ref<RHIComputeShader> shader;
    Ref<RHIComputePipeline> pipeline;
    Ref<UniformBufferContent> parameters;
    Scope<SubmissionBufferPool> parameterPool;
    std::vector<HistoryEntry> histories;
    Ref<RHITexture> history, output;
    FrameHistory current, previous;
    uint32 width = 0, height = 0, sample = 0;
    // 颜色历史失效不意味着物体变换失效，例如只修改灯光时。
    bool historyValid = false, motionValid = false, initialized = false;
    bool stationaryCamera = false;
};
}
