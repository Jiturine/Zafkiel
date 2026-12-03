#include <catch2/catch_test_macros.hpp>
#include "../support/FatalError.h"
#include "Function/RenderGraph/RenderGraph.h"
using namespace Zafkiel;
namespace
{
RHITextureDesc Array()
{
    return {.width = 16,
             .height = 16,
             .format = ImageFormat::RGBA8,
             .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Storage | ImageUsageFlags::ColorAttachment,
             .mipLevels = 3,
             .arrayLayers = 3,
             .dimension = TextureDimension::Texture2DArray};
}
RHITextureViewDesc Slice(uint32 mip, uint32 layer)
{
    return {.subresources = {mip, 1, layer, 1}};
}
class Texture final : public RHITexture
{
  public:
    Texture(const RHITextureDesc &d) : RHITexture(d)
    {
    }
};
class View final : public RHITexture
{
    Ref<RHITexture> owner;
    RHITextureSubresourceRange range;

  public:
    View(Ref<RHITexture> t, RHITextureViewDesc d)
        : RHITexture(ResolveTextureViewDesc(t->GetDesc(), d)), owner(t),
          range(ResolveTextureSubresourceRange(t->GetDesc(), d))
    {
    }
    RHITexture *GetOwnerTexture() override
    {
        return owner.get();
    }
    RHITextureSubresourceRange GetSubresourceRange() const override
    {
        return range;
    }
};
} // 匿名命名空间
TEST_CASE("RG disjoint mip and layer views do not keep unrelated producers alive")
{
    RenderGraph graph;
    auto root = graph.CreateTexture("Array", Array());
    auto a = graph.CreateTextureView(root, Slice(0, 0));
    auto b = graph.CreateTextureView(root, Slice(1, 0));
    auto c = graph.CreateTextureView(root, Slice(0, 1));
    graph.AddPass("A", [&](auto &g) { g.Write(a, RenderGraphTextureUsage::UnorderedAccess); }, [](auto &) {});
    auto unusedB = graph.AddPass(
        "B", [&](auto &g) { g.Write(b, RenderGraphTextureUsage::UnorderedAccess); }, [](auto &) {});
    auto unusedC = graph.AddPass(
        "C", [&](auto &g) { g.Write(c, RenderGraphTextureUsage::UnorderedAccess); }, [](auto &) {});
    graph.AddPass(
        "ReadA",
        [&](auto &g) {
            g.Read(a, RenderGraphTextureUsage::ShaderResourceCompute);
            g.SetSideEffect();
        },
        [](auto &) {});
    graph.Compile();
    REQUIRE(graph.IsPassCulled(unusedB));
    REQUIRE(graph.IsPassCulled(unusedC));
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"A", "ReadA"});
    REQUIRE(graph.GetLifetime(root).lastPass == 1);
}
TEST_CASE("RG validates initialization for each mip and layer")
{
    RenderGraph graph;
    auto root = graph.CreateTexture("Array", Array());
    auto a = graph.CreateTextureView(root, Slice(0, 0));
    graph.AddPass(
        "WriteOne", [&](auto &g) { g.Write(a, RenderGraphTextureUsage::UnorderedAccess); }, [](auto &) {});
    graph.AddPass(
        "ReadAll",
        [&](auto &g) {
            g.Read(root, RenderGraphTextureUsage::ShaderResourceCompute);
            g.SetSideEffect();
        },
        [](auto &) {});
    REQUIRE_ENGINE_FATAL(graph.Compile());
}
TEST_CASE("RG supports reading one mip while writing another in one pass")
{
    RenderGraph graph;
    auto root = graph.CreateTexture("Array", Array());
    auto a = graph.CreateTextureView(root, Slice(0, 0)), b = graph.CreateTextureView(root, Slice(1, 0));
    graph.AddPass(
        "Initialize", [&](auto &g) { g.Write(a, RenderGraphTextureUsage::UnorderedAccess); }, [](auto &) {});
    graph.AddPass(
        "Reduce",
        [&](auto &g) {
            g.Read(a, RenderGraphTextureUsage::ShaderResourceCompute);
            g.Write(b, RenderGraphTextureUsage::UnorderedAccess);
        },
        [](auto &) {});
    graph.Export(b, RHITextureState::ShaderReadCompute());
    graph.Compile();
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"Initialize", "Reduce"});
}
TEST_CASE("RG normalizes nested views to their absolute root range")
{
    RenderGraph graph;
    auto root = graph.CreateTexture("Array", Array());
    auto parent = graph.CreateTextureView(
        root, {.dimension = TextureDimension::Texture2DArray, .subresources = {1, 2, 1, 2}});
    auto nested = graph.CreateTextureView(parent, Slice(1, 0));
    auto direct = graph.CreateTextureView(root, Slice(2, 1));
    graph.AddPass(
        "Write", [&](auto &g) { g.Write(direct, RenderGraphTextureUsage::UnorderedAccess); }, [](auto &) {});
    graph.AddPass(
        "Read",
        [&](auto &g) {
            g.Read(nested, RenderGraphTextureUsage::ShaderResourceCompute);
            g.SetSideEffect();
        },
        [](auto &) {});
    graph.Compile();
    REQUIRE(graph.GetExecutionOrder().size() == 2);
}
TEST_CASE("RG imports canonicalize the owner of preexisting RHI views")
{
    auto texture = CreateRef<Texture>(Array());
    auto view = CreateRef<View>(texture, Slice(1, 2));
    RenderGraph graph;
    auto slice = graph.ImportTexture("Slice", view, RHITextureState::ShaderReadCompute(),
                                     RHITextureState::ShaderReadCompute());
    auto root = graph.ImportTexture("Root", texture, RHITextureState::ShaderReadCompute(),
                                    RHITextureState::ShaderReadCompute());
    graph.AddPass(
        "Writer", [&](auto &g) { g.Write(root, RenderGraphTextureUsage::UnorderedAccess); }, [](auto &) {});
    graph.AddPass(
        "Reader",
        [&](auto &g) {
            g.Read(slice, RenderGraphTextureUsage::ShaderResourceCompute);
            g.SetSideEffect();
        },
        [](auto &) {});
    graph.Compile();
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"Writer", "Reader"});
}
TEST_CASE("RG rejects conflicting import states and overlapping pass usages")
{
    auto texture = CreateRef<Texture>(Array());
    auto view = CreateRef<View>(texture, Slice(1, 0));
    RenderGraph graph;
    auto root = graph.ImportTexture("Root", texture, RHITextureState::ShaderReadCompute(),
                                    RHITextureState::ShaderReadCompute());
    REQUIRE_ENGINE_FATAL(graph.ImportTexture("Conflicting", view, RHITextureState::ShaderReadGraphics(),
                                             RHITextureState::ShaderReadGraphics()));
    auto slice = graph.CreateTextureView(root, Slice(1, 0));
    REQUIRE_ENGINE_FATAL(graph.AddPass(
        "Conflict",
        [&](auto &g) {
            g.Read(root, RenderGraphTextureUsage::ShaderResourceCompute);
            g.Write(slice, RenderGraphTextureUsage::UnorderedAccess);
        },
        [](auto &) {}));
}

TEST_CASE("RG checks all view reads before marking any same-pass writes initialized")
{
    for (bool writeFirst : {false, true})
    {
        RenderGraph graph;
        const auto root = graph.CreateTexture("Array", Array());
        const auto readView = graph.CreateTextureView(root, Slice(0, 0));
        const auto writeView = graph.CreateTextureView(root, Slice(0, 0));
        graph.AddPass("InvalidInitialization", [=](RenderGraph &rg) {
            if (writeFirst) rg.Write(writeView, RenderGraphTextureUsage::UnorderedAccess);
            rg.Read(readView, RenderGraphTextureUsage::UnorderedAccess);
            if (!writeFirst) rg.Write(writeView, RenderGraphTextureUsage::UnorderedAccess);
            rg.SetSideEffect();
        }, [](RenderGraph &) {});
        REQUIRE_ENGINE_FATAL(graph.Compile());
    }
}
