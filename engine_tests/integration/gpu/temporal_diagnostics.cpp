#include "temporal_diagnostics.h"
#include "Function/Render/Passes/ShadowPass.h"
#include "Function/Render/Renderer.h"
#include "Resource/AssetManager.h"
#include "Resource/MeshAsset.h"
#include <glm/gtc/packing.hpp>
namespace Zafkiel::Tests {
void TemporalDiagnostics::OnSubmitted(RHISubmissionId submission, const RenderFrameData &frame, const TemporalAAPass &pass)
{
    if (motionValidationQueued)
    {
        motionValidation->OnSubmitted(submission);
        GlobalRHI->WaitForSubmission(submission); // 阻塞等待只用于测试框架。
        const auto results = motionValidation->PollCompleted();
        if (results.size() != 3) Log::Fatal("Motion vector readback incomplete");
        const auto *motion = results[0].data.Data<uint16>();
        const auto *position = results[1].data.Data<uint16>();
        const auto *entity = results[2].data.Data<uint32>();
        auto unpack = [](uint16 value) { return glm::unpackHalf2x16(uint32(value)).x; };
        std::unordered_map<uint32, const Renderable *> objects;
        for (const auto &object : frame.renderables) objects.emplace(static_cast<uint32>(object.entityID), &object);
        uint32 checked = 0;
        const mat4 currentVP = frame.projectionMatrix * frame.viewMatrix;
        for (uint32 i = 0; i < width * height; ++i)
        {
            if (unpack(motion[i*4+3]) < 0.5f) continue;
            auto object = objects.find(entity[i]);
            if (object == objects.end() || !pass.HasPreviousModel(*object->second))
                Log::Fatal("Motion vector marked a new object as history-valid");
            const vec4 world(unpack(position[i*4]), unpack(position[i*4+1]), unpack(position[i*4+2]), 1);
            const vec4 oldWorld = pass.PreviousModel(*object->second) * glm::inverse(object->second->modelMatrix) * world;
            const vec4 currentClip = currentVP * world, oldClip = pass.PreviousViewProjection() * oldWorld;
            if (currentClip.w < 0.001f || oldClip.w < 0.001f) continue;
            const vec2 expected = (vec2(currentClip) / currentClip.w - vec2(oldClip) / oldClip.w) * 0.5f;
            const float expectedDepth = -(pass.PreviousView() * oldWorld).z;
            // 静态场景验证必须能检测亚像素抖动误差；动态场景则保留容差，
            // 以适应半精度浮点世界坐标读回造成的误差。
            const bool stationary = frame.viewMatrix == pass.PreviousView() &&
                object->second->modelMatrix == pass.PreviousModel(*object->second);
            const vec2 tolerance = stationary ? vec2(0.25f / width, 0.25f / height) : vec2(0.003f);
            if (std::abs(unpack(motion[i*4]) - expected.x) > tolerance.x ||
                std::abs(unpack(motion[i*4+1]) - expected.y) > tolerance.y ||
                std::abs(unpack(motion[i*4+2]) - expectedDepth) > std::max(0.1f, expectedDepth*0.02f))
                Log::Fatal("GBuffer motion vector disagrees with matrix reprojection");
            ++checked;
        }
        if (!checked) Log::Fatal("Motion vector validation found no scene pixels");
        Log::Info("Scene motion vector GPU validation passed: {} pixels", checked);
        motionValidationQueued = false;
        motionValidation.reset();
    }
    if (sequenceValidation)
    {
        // 仅用于诊断的读回操作；正常渲染路径不会在这里等待。
        sequenceValidation->OnSubmitted(submission);
        GlobalRHI->WaitForSubmission(submission);
        const auto results = sequenceValidation->PollCompleted();
        if (results.size()!=2) Log::Fatal("TAA temporal sequence readback incomplete");
        std::vector<vec4> input(width*height), resolved(width*height);
        auto decode = [](const RenderGraphTextureReadback::Result &result, uint32 pixel)
        {
            const auto *p=result.data.Data<uint16>()+pixel*4;
            return vec4(glm::unpackHalf2x16(uint32(p[0])|(uint32(p[1])<<16)),
                        glm::unpackHalf2x16(uint32(p[2])|(uint32(p[3])<<16)));
        };
        auto difference = [](const vec4 &a, const vec4 &b)
        {
            const glm::vec3 ca=glm::max(glm::vec3(a),glm::vec3(0)), cb=glm::max(glm::vec3(b),glm::vec3(0));
            const auto delta=glm::abs(ca/(ca+1.0f)-cb/(cb+1.0f));
            return (delta.x+delta.y+delta.z)/3.0f;
        };
        double inputChange=0, resolvedChange=0, edgeInputChange=0, edgeResolvedChange=0;
        uint32 edgePixels=0;
        const bool comparable=previousInputImage.size()==input.size() && previousResolvedImage.size()==resolved.size();
        for(uint32 i=0;i<width*height;++i)
        {
            input[i]=decode(results[0],i); resolved[i]=decode(results[1],i);
            if(!comparable) continue;
            const float before=difference(input[i],previousInputImage[i]);
            const float after=difference(resolved[i],previousResolvedImage[i]);
            inputChange+=before; resolvedChange+=after;
            if((resolved[i].w<0)!=(previousResolvedImage[i].w<0))
            { edgeInputChange+=before; edgeResolvedChange+=after; ++edgePixels; }
        }
        if(comparable)
            Log::Info("TAA scene temporal frame={} meanDelta input={} resolved={} silhouettePixels={} edgeDelta input={} resolved={}",
                      sequenceFrames,inputChange/input.size(),resolvedChange/resolved.size(),edgePixels,
                      edgeInputChange/std::max(1u,edgePixels),edgeResolvedChange/std::max(1u,edgePixels));
        previousInputImage=std::move(input); previousResolvedImage=std::move(resolved);
        ++sequenceFrames;
        sequenceValidation.reset();
    }
}
void ValidateShadowProjection(const RenderFrameData &frameData, const Zafkiel::ShadowPass &pass)
{
        uint32 inside = 0, outside = 0;
        const float nearZ = Maths::GetAPI() == GraphicsAPI::Vulkan ? 0.0f : -1.0f;
        const float farZ = 1.0f;
        glm::vec3 sceneMin(std::numeric_limits<float>::max()), sceneMax(-std::numeric_limits<float>::max());
        glm::vec3 clipMin(std::numeric_limits<float>::max()), clipMax(-std::numeric_limits<float>::max());
        for (const auto &object : frameData.renderables)
        {
            auto asset = AssetManager::Instance().GetAsset(object.meshAssetHandle).As<MeshAsset>();
            bool anyInside = false;
            for (const auto &vertex : asset->GetVertices())
            {
                const glm::vec3 world = glm::vec3(object.modelMatrix * vec4(vertex.position, 1));
                sceneMin = glm::min(sceneMin, world); sceneMax = glm::max(sceneMax, world);
                const glm::vec4 clip = pass.lightViewProj * glm::vec4(world, 1);
                const glm::vec3 ndc = glm::vec3(clip) / clip.w;
                clipMin = glm::min(clipMin, ndc); clipMax = glm::max(clipMax, ndc);
                if (std::abs(ndc.x) > 1.0001f || std::abs(ndc.y) > 1.0001f || ndc.z < nearZ - 0.0001f || ndc.z > farZ + 0.0001f)
                    Log::Fatal("Scene-fitted shadow projection clipped a caster vertex");
                anyInside |= std::abs(ndc.x) <= 1 && std::abs(ndc.y) <= 1 && ndc.z >= nearZ && ndc.z <= farZ;
            }
            if (anyInside) ++inside; else ++outside;
        }
        Log::Info("Shadow projection validation: objects inside={} outside={}", inside, outside);
        Log::Info("Shadow world bounds min=({}, {}, {}) max=({}, {}, {})", sceneMin.x,sceneMin.y,sceneMin.z,sceneMax.x,sceneMax.y,sceneMax.z);
        Log::Info("Shadow NDC bounds min=({}, {}, {}) max=({}, {}, {})", clipMin.x,clipMin.y,clipMin.z,clipMax.x,clipMax.y,clipMax.z);
        auto *objectBlock = pass.vertexShader->GetResourceTable().GetResourceType("MeshObjectUBO")->As<ShaderReflection::UniformBlock>();
        Log::Info("Shadow MeshObjectUBO size={}", objectBlock->GetSize());
}
}
