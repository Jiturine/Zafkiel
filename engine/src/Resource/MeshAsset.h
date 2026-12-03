#pragma once

#include "Resource/Asset.h"

namespace Zafkiel
{

struct MeshVertex
{
    vec3 position{};
    vec3 normal{};
    vec4 tangent{};
    vec2 texCoords{};
    vec2 texCoords1{};
    vec2 texCoords2{};
    vec2 texCoords3{};
};

class MeshAsset : public Asset
{
  public:
    virtual AssetType GetAssetType() const override { return AssetType::Mesh; }

    MeshAsset(AssetHandle handle, std::vector<MeshVertex> &&vertices, std::vector<uint32> &&indices)
        : Asset(handle), vertices(MoveTemp(vertices)), indices(MoveTemp(indices))
    {
        if (!this->vertices.empty())
        {
            boundsMin = boundsMax = glm::vec3(this->vertices.front().position);
            for (const auto &vertex : this->vertices)
            {
                boundsMin = glm::min(boundsMin, glm::vec3(vertex.position));
                boundsMax = glm::max(boundsMax, glm::vec3(vertex.position));
            }
        }
    }

    ~MeshAsset()
    {
    }

    const std::vector<MeshVertex> &GetVertices() const { return vertices; }
    const std::vector<uint32> &GetIndices() const { return indices; }
    const glm::vec3 &GetBoundsMin() const { return boundsMin; }
    const glm::vec3 &GetBoundsMax() const { return boundsMax; }

  private:
    std::vector<MeshVertex> vertices;
    std::vector<uint32> indices;
    glm::vec3 boundsMin{0}, boundsMax{0};
};

}
