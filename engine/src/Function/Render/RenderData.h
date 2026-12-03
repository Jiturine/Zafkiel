#pragma once
#include "Core/Maths/Maths.h"
#include "Resource/Asset.h"
#include "Function/Scene/Entity.h"

namespace Zafkiel
{

struct Renderable
{
    uint32 index;
    EntityID entityID;
    mat4 modelMatrix;
    AssetHandle meshAssetHandle;
    AssetHandle materialAssetHandle;
    UUID uuid = 0;
};

struct DirectionalLight
{
    vec3 direction = glm::normalize(vec3(-0.4f, -1.0f, -0.3f));
    vec3 color = vec3(1.0f);
    float intensity = 3.0f;
};

// 在渲染线程组装的单视图算法输入，属于 Render 层，而非 RHI 层。
struct RenderFrameData
{
    mat4 viewMatrix = mat4(1);
    mat4 projectionMatrix = mat4(1);
    vec3 cameraPos = vec3(0);

    DirectionalLight directionalLight;

    std::vector<Renderable> renderables;
};

}
