#pragma once
#include "Function/Render/Passes/TemporalAAPass.h"
#include "Function/RenderGraph/RenderGraphUtils.h"

namespace Zafkiel::Tests {
class TemporalDiagnostics
{
public:
    void Queue(RenderGraph &graph, RenderGraphTextureHandle motion,
               RenderGraphTextureHandle position, RenderGraphTextureHandle entityID,
               RenderGraphTextureHandle input, RenderGraphTextureHandle resolved,
               uint32 w, uint32 h, uint32 frameIndex)
    {
        width=w; height=h;
        if (frameIndex > 0)
        {
            motionValidation = CreateScope<RenderGraphTextureReadback>("Motion.Validation");
            motionValidation->EnqueueCopy(graph,motion,{.width=w,.height=h},w*h*8);
            motionValidation->EnqueueCopy(graph,position,{.width=w,.height=h},w*h*8);
            motionValidation->EnqueueCopy(graph,entityID,{.width=w,.height=h},w*h*4);
            motionValidationQueued=true;
        }
        if (frameIndex>=8 && sequenceFrames<16)
        {
            sequenceValidation=CreateScope<RenderGraphTextureReadback>("TAA.Sequence");
            sequenceValidation->EnqueueCopy(graph,input,{.width=w,.height=h},w*h*8);
            sequenceValidation->EnqueueCopy(graph,resolved,{.width=w,.height=h},w*h*8);
        }
    }
    void OnSubmitted(RHISubmissionId submission, const RenderFrameData &frame, const TemporalAAPass &pass);
private:
    uint32 width=0,height=0,sequenceFrames=0;
    bool motionValidationQueued=false;
    Scope<RenderGraphTextureReadback> motionValidation,sequenceValidation;
    std::vector<vec4> previousInputImage,previousResolvedImage;
};
}
