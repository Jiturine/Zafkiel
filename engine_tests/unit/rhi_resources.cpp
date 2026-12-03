#include <catch2/catch_test_macros.hpp>
#include "../support/FatalError.h"

#include <Function/RHI/RHIResources.h>
#include <Resource/MeshAsset.h>
#include "Function/Render/Camera.h"
#include "Resource/MaterialAsset.h"

using namespace Zafkiel;

TEST_CASE("Sampled texture binding distinguishes 2D textures from cubes")
{
    RHITexture cube({.format = ImageFormat::RGBA32F, .usages = ImageUsageFlags::Sampled,
                     .arrayLayers = 6, .dimension = TextureDimension::TextureCube});
    RHITexture flat({.format = ImageFormat::RGBA32F, .usages = ImageUsageFlags::Sampled});
    auto *cubeType = ShaderReflection::GetSampledImageType(ShaderReflection::SamplerType::TextureCube);
    auto *flatType = ShaderReflection::GetSampledImageType(ShaderReflection::SamplerType::Texture2D);
    REQUIRE_NOTHROW(ValidateSampledTextureBinding(cubeType, &cube));
    REQUIRE_NOTHROW(ValidateSampledTextureBinding(flatType, &flat));
    REQUIRE_ENGINE_FATAL(ValidateSampledTextureBinding(cubeType, &flat));
    REQUIRE_ENGINE_FATAL(ValidateSampledTextureBinding(flatType, &cube));
}

TEST_CASE("Recoverable format errors log and return an invalid sentinel")
{
    const auto invalid = static_cast<ImageFormat>(0x7fffffff);
    REQUIRE(ImageFormatToBytes(invalid) == 0);
    REQUIRE(ImageFormatToChannels(invalid) == 0);
    REQUIRE(GetSizeOfShaderFundamentalType(ShaderFundamentalType::None) == 0);
}

TEST_CASE("Invalid viewport dimensions preserve the last valid camera projection")
{
    Camera camera;
    camera.SetPerspective(45, 0.1f, 100);
    camera.SetViewportSize(1280, 720);
    const mat4 projection = camera.GetProjectionMatrix();
    camera.SetViewportSize(0, 720);
    REQUIRE(camera.GetProjectionMatrix() == projection);
    REQUIRE(camera.GetViewportWidth() == 0);
    camera.SetViewportSize(1280, 0);
    REQUIRE(camera.GetProjectionMatrix() == projection);
    REQUIRE(camera.GetViewportHeight() == 0);
    camera.SetViewportSize(1280, 720);
    REQUIRE(camera.GetViewportWidth() == 1280);
    REQUIRE(camera.GetViewportHeight() == 720);
    REQUIRE(camera.GetProjectionMatrix() == projection);
}

TEST_CASE("Camera owns a valid default view and projection without ECS")
{
    Camera camera;
    REQUIRE(camera.GetID() != 0);
    REQUIRE(camera.GetViewportWidth() == 1);
    REQUIRE(camera.GetViewportHeight() == 1);
    REQUIRE(camera.GetViewMatrix() == Maths::LookAt(vec3(0), vec3(0, 0, 1), vec3(0, 1, 0)));
    REQUIRE(camera.GetProjectionMatrix() == Maths::Ortho(-5, 5, -5, 5, -1, 1));
}

TEST_CASE("Camera position and orientation produce a consistent world to view transform")
{
    Camera camera;
    camera.SetPosition(vec3(3, 4, 5));
    camera.SetLookAtDir(vec3(2, -1, -4));
    const auto origin = camera.GetViewMatrix() * vec4(camera.GetPosition(), 1);
    const auto forward = camera.GetViewMatrix() * vec4(camera.GetPosition() + camera.GetLookAtDir(), 1);
    REQUIRE(glm::length(glm::vec3(origin)) < 1e-5f);
    REQUIRE(std::abs(glm::length(glm::vec3(camera.GetLookAtDir())) - 1) < 1e-5f);
    REQUIRE(std::abs(forward.x) < 1e-5f);
    REQUIRE(std::abs(forward.y) < 1e-5f);
    REQUIRE(std::abs(forward.z + 1) < 1e-5f);
    const auto stationaryView = camera.GetViewMatrix();
    camera.SetLookAtDir(camera.GetLookAtDir(), camera.GetUpDirection());
    camera.SetLookAtDir(camera.GetLookAtDir(), camera.GetUpDirection());
    REQUIRE(camera.GetViewMatrix() == stationaryView);
}

TEST_CASE("Camera snapshots preserve identity but not later mutable state")
{
    Camera camera;
    camera.SetPosition(vec3(1, 2, 3));
    camera.SetPerspective(55, 0.1f, 100);
    camera.SetViewportSize(1280, 720);
    const Camera snapshot = camera;
    Camera independent;
    REQUIRE(snapshot.GetID() == camera.GetID());
    REQUIRE(independent.GetID() != camera.GetID());
    camera.SetPosition(vec3(4, 5, 6));
    camera.SetViewportSize(640, 480);
    camera.MarkCut();
    REQUIRE(snapshot.GetPosition() == vec3(1, 2, 3));
    REQUIRE(snapshot.GetViewportWidth() == 1280);
    REQUIRE(snapshot.GetViewportHeight() == 720);
    REQUIRE(snapshot.GetProjectionMatrix() != camera.GetProjectionMatrix());
    REQUIRE(snapshot.GetCutRevision() == 0);
    REQUIRE(camera.GetCutRevision() == 1);
    camera.SetPosition(vec3(7, 8, 9));
    camera.SetLookAtDir(vec3(0, 0, -1));
    REQUIRE(camera.GetCutRevision() == 1);
}

TEST_CASE("Camera rejects degenerate or nonfinite poses without damaging its view")
{
    Camera camera;
    const auto view = camera.GetViewMatrix();
    camera.SetLookAtDir(vec3(0));
    REQUIRE(camera.GetViewMatrix() == view);
    camera.SetLookAtDir(vec3(0, 1, 0));
    REQUIRE(camera.GetViewMatrix() == view);
    camera.SetLookAtDir(vec3(0, 0, 1), vec3(0));
    REQUIRE(camera.GetViewMatrix() == view);
    camera.SetPosition(vec3(std::numeric_limits<float>::infinity(), 0, 0));
    REQUIRE(camera.GetPosition() == vec3(0));
    REQUIRE(camera.GetViewMatrix() == view);
}

TEST_CASE("Failed optional texture imports leave material fallback bindings available")
{
    MaterialAsset material(AssetHandle{42}, "FallbackTest", ShaderFamily::PBR);
    material.SetTexture2D("DiffuseTexture", AssetHandle{43});
    REQUIRE(material.GetParameters().contains("DiffuseTexture"));
    material.SetTexture2D("DiffuseTexture", AssetHandle{0});
    REQUIRE_FALSE(material.GetParameters().contains("DiffuseTexture"));
}

TEST_CASE("Uniform parameter paths use strict member and array syntax")
{
    const UniformParameterPath valid = UniformParameterPath::Parse("lights[12].color");
    REQUIRE(valid.elems.size() == 3);
    REQUIRE(valid.elems[0].type == UniformParameterPath::Indent);
    REQUIRE(valid.elems[0].name == "lights");
    REQUIRE(valid.elems[1].type == UniformParameterPath::Index);
    REQUIRE(valid.elems[1].index == 12);
    REQUIRE(valid.elems[2].name == "color");

    REQUIRE(UniformParameterPath::Parse(".value").elems.empty());
    REQUIRE(UniformParameterPath::Parse("value..member").elems.empty());
    REQUIRE(UniformParameterPath::Parse("value[abc]").elems.empty());
    REQUIRE(UniformParameterPath::Parse("value[0]member").elems.empty());
}

TEST_CASE("Texture views normalize mip and array subresource ranges")
{
    const RHITextureDesc texture{
        .width = 256,
        .height = 128,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled,
        .mipLevels = 9,
        .arrayLayers = 8,
        .dimension = TextureDimension::Texture2DArray,
    };
    const RHITextureViewDesc view{
        .dimension = TextureDimension::Texture2DArray,
        .subresources = {
            .baseMipLevel = 3,
            .mipLevelCount = 2,
            .baseArrayLayer = 2,
            .arrayLayerCount = 4,
        },
    };

    const RHITextureSubresourceRange range = ResolveTextureSubresourceRange(texture, view);
    REQUIRE(range.baseMipLevel == 3);
    REQUIRE(range.mipLevelCount == 2);
    REQUIRE(range.baseArrayLayer == 2);
    REQUIRE(range.arrayLayerCount == 4);

    const RHITextureDesc resolved = ResolveTextureViewDesc(texture, view);
    REQUIRE(resolved.width == 32);
    REQUIRE(resolved.height == 16);
    REQUIRE(resolved.mipLevels == 2);
    REQUIRE(resolved.arrayLayers == 4);
    REQUIRE(resolved.dimension == TextureDimension::Texture2DArray);
}

TEST_CASE("Texture views validate 2D cube and out-of-range selections")
{
    const RHITextureDesc texture{
        .width = 64,
        .height = 64,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled,
        .mipLevels = 7,
        .arrayLayers = 12,
        .dimension = TextureDimension::TextureCube,
    };

    REQUIRE_ENGINE_FATAL(ResolveTextureSubresourceRange(texture, {
        .dimension = TextureDimension::Texture2D,
        .subresources = {.baseArrayLayer = 0, .arrayLayerCount = 2},
    }));
    REQUIRE_ENGINE_FATAL(ResolveTextureSubresourceRange(texture, {
        .dimension = TextureDimension::TextureCube,
        .subresources = {.baseArrayLayer = 0, .arrayLayerCount = 5},
    }));
    REQUIRE_ENGINE_FATAL(ResolveTextureSubresourceRange(texture, {
        .dimension = TextureDimension::Texture2D,
        .subresources = {.baseMipLevel = 7, .baseArrayLayer = 0, .arrayLayerCount = 1},
    }));

    const auto remaining = ResolveTextureSubresourceRange(texture, {
        .dimension = TextureDimension::TextureCube,
        .subresources = {.baseMipLevel = 2, .baseArrayLayer = 6},
    });
    REQUIRE(remaining.mipLevelCount == 5);
    REQUIRE(remaining.arrayLayerCount == 6);
}

TEST_CASE("Mesh bounds preserve asset scale for shadow fitting")
{
    std::vector<MeshVertex> vertices{
        {.position = vec3(-1900, -120, -1100)},
        {.position = vec3(1800, 1400, 1100)},
        {.position = vec3(10, 20, 30)}};
    MeshAsset mesh(AssetHandle{123}, std::move(vertices), std::vector<uint32>{0,1,2});
    REQUIRE(mesh.GetBoundsMin().x == -1900);
    REQUIRE(mesh.GetBoundsMin().y == -120);
    REQUIRE(mesh.GetBoundsMin().z == -1100);
    REQUIRE(mesh.GetBoundsMax().x == 1800);
    REQUIRE(mesh.GetBoundsMax().y == 1400);
    REQUIRE(mesh.GetBoundsMax().z == 1100);
    MeshAsset empty(AssetHandle{124}, {}, {});
    REQUIRE(empty.GetBoundsMin() == glm::vec3(0));
    REQUIRE(empty.GetBoundsMax() == glm::vec3(0));
}
