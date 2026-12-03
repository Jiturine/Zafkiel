#include <catch2/catch_test_macros.hpp>
#include "../support/FatalError.h"

#include <Function/RenderGraph/RenderGraph.h>
#include <Function/RenderGraph/RenderGraphUtils.h>

using namespace Zafkiel;

namespace
{

class TestTexture final : public RHITexture
{
  public:
    explicit TestTexture(const RHITextureDesc &desc) : RHITexture(desc) {}
};

class TestBuffer final : public RHIBuffer
{
  public:
    explicit TestBuffer(const RHIBufferDesc &desc) : RHIBuffer(desc) {}
};

RHITextureDesc MakeColorTexture()
{
    return {
        .width = 64,
        .height = 64,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::ColorAttachment,
    };
}

}

TEST_CASE("RenderGraph directly creates resources and scopes setup declarations")
{
    RenderGraph graph;
    auto texture = graph.CreateTexture("DirectCreate", MakeColorTexture());
    graph.Export(texture, RHITextureState::ShaderReadGraphics());
    bool setupCalled = false;
    graph.AddPass("Write", [&](RenderGraph &rg) {
        REQUIRE(&rg == &graph);
        setupCalled = true;
        rg.Write(texture, RenderGraphTextureUsage::RenderTarget);
    }, [](RenderGraph &) {});
    REQUIRE(setupCalled);
    REQUIRE_ENGINE_FATAL(graph.Write(texture, RenderGraphTextureUsage::RenderTarget));
    REQUIRE_ENGINE_FATAL(graph.Read(texture, RenderGraphTextureUsage::ShaderResource));
    REQUIRE_ENGINE_FATAL(graph.SetSideEffect());
    REQUIRE_ENGINE_FATAL(graph.GetTexture(texture));
    REQUIRE_ENGINE_FATAL(graph.GetCommandList());
    graph.Compile();
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"Write"});
    REQUIRE(graph.GetLifetime(texture).firstPass == 0);
    REQUIRE_ENGINE_FATAL(graph.CreateTexture("AfterCompile", MakeColorTexture()));
    REQUIRE_ENGINE_FATAL(graph.Export(texture, RHITextureState::ShaderReadGraphics()));
    REQUIRE_ENGINE_FATAL(graph.GetExportedTexture(texture));
}

TEST_CASE("RenderGraph rejects physical access compilation and nested passes during setup")
{
    RenderGraph graph;
    auto texture = graph.CreateTexture("Texture", MakeColorTexture());
    REQUIRE_ENGINE_FATAL(graph.AddPass("GetPhysical", [&](RenderGraph &rg) {
        rg.Write(texture, RenderGraphTextureUsage::RenderTarget);
        rg.GetTexture(texture);
    }, [](RenderGraph &) {}));
    REQUIRE_ENGINE_FATAL(graph.AddPass("GetCommands", [](RenderGraph &rg) {
        rg.GetCommandList();
    }, [](RenderGraph &) {}));
    REQUIRE_ENGINE_FATAL(graph.AddPass("CompileDuringSetup", [](RenderGraph &rg) {
        rg.Compile();
    }, [](RenderGraph &) {}));
    REQUIRE_ENGINE_FATAL(graph.AddPass("Nested", [](RenderGraph &rg) {
        rg.AddPass("Inner", [](RenderGraph &) {}, [](RenderGraph &) {});
    }, [](RenderGraph &) {}));
}

TEST_CASE("RenderGraph clears the active pass after consecutive setup callbacks")
{
    RenderGraph graph;
    const auto texture = graph.CreateTexture("SetupState", MakeColorTexture());
    graph.AddPass("Producer", [=](RenderGraph &rg) {
        rg.Write(texture, RenderGraphTextureUsage::RenderTarget);
    }, [](RenderGraph &) {});

    REQUIRE_ENGINE_FATAL(graph.SetSideEffect());
    REQUIRE_ENGINE_FATAL(graph.Write(texture, RenderGraphTextureUsage::RenderTarget));

    graph.AddPass("Consumer", [=](RenderGraph &rg) {
        rg.Read(texture, RenderGraphTextureUsage::ShaderResource);
        rg.SetSideEffect();
    }, [](RenderGraph &) {});

    REQUIRE_ENGINE_FATAL(graph.SetSideEffect());
    REQUIRE_ENGINE_FATAL(graph.Read(texture, RenderGraphTextureUsage::ShaderResource));
    graph.Compile();
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"Producer", "Consumer"});
}

TEST_CASE("RenderGraph derives pass order from resource hazards")
{
    RenderGraph graph;
    RenderGraphTextureHandle sceneColor;
    RenderGraphTextureHandle postColor;

    graph.AddPass("Geometry",
        [&](RenderGraph &rg)
        {
            sceneColor = rg.CreateTexture("SceneColor", MakeColorTexture());
            rg.Write(sceneColor, RenderGraphTextureUsage::RenderTarget);
        }, [](RenderGraph &) {});

    graph.AddPass("PostProcess",
        [&](RenderGraph &rg)
        {
            rg.Read(sceneColor, RenderGraphTextureUsage::ShaderResource);
            postColor = rg.CreateTexture("PostColor", MakeColorTexture());
            rg.Write(postColor, RenderGraphTextureUsage::RenderTarget);
            rg.Export(postColor, RHITextureState::ShaderReadGraphics());
        }, [](RenderGraph &) {});

    graph.Compile();

    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"Geometry", "PostProcess"});
    REQUIRE(graph.GetLifetime(sceneColor).firstPass == 0);
    REQUIRE(graph.GetLifetime(sceneColor).lastPass == 1);
}

TEST_CASE("RenderGraph culls an unobservable branch")
{
    RenderGraph graph;
    RenderGraphPassHandle unused;

    unused = graph.AddPass("Unused",
        [](RenderGraph &rg)
        {
            auto texture = rg.CreateTexture("UnusedTexture", MakeColorTexture());
            rg.Write(texture, RenderGraphTextureUsage::RenderTarget);
        }, [](RenderGraph &) {});

    graph.AddPass("SideEffect",
        [](RenderGraph &rg) { rg.SetSideEffect(); },
        [](RenderGraph &) {});

    graph.Compile();

    REQUIRE(graph.IsPassCulled(unused));
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"SideEffect"});
}

TEST_CASE("RenderGraph rejects reading an uninitialized transient resource")
{
    RenderGraph graph;
    graph.AddPass("InvalidRead",
        [](RenderGraph &rg)
        {
            auto texture = rg.CreateTexture("NeverWritten", MakeColorTexture());
            rg.Read(texture, RenderGraphTextureUsage::ShaderResource);
            rg.SetSideEffect();
        }, [](RenderGraph &) {});

    REQUIRE_ENGINE_FATAL(graph.Compile());
}

TEST_CASE("RenderGraph rejects dependencies on passes that do not exist yet")
{
    RenderGraph graph;
    RenderGraphPassHandle first = graph.AddPass("First",
        [](RenderGraph &rg) { rg.SetSideEffect(); },
        [](RenderGraph &) {});

    RenderGraphPassHandle second = graph.AddPass("Second",
        [&](RenderGraph &rg)
        {
            rg.DependsOn(first);
            rg.SetSideEffect();
        }, [](RenderGraph &) {});

    REQUIRE_ENGINE_FATAL(graph.AddPass("InvalidBackReference",
        [&](RenderGraph &rg) { rg.DependsOn({second.index + 2}); },
        [](RenderGraph &) {}));
}

TEST_CASE("RenderGraph rejects invalid resource and pass handles")
{
    RenderGraph graph;
    graph.Compile();
    REQUIRE_ENGINE_FATAL(graph.GetLifetime(RenderGraphTextureHandle{}));
    REQUIRE_ENGINE_FATAL(graph.GetLifetime(RenderGraphBufferHandle{}));
    REQUIRE_ENGINE_FATAL(graph.GetLifetime(RenderGraphTextureHandle{99}));
    REQUIRE_ENGINE_FATAL(graph.IsPassCulled(RenderGraphPassHandle{}));
    REQUIRE_ENGINE_FATAL(graph.IsPassCulled(RenderGraphPassHandle{99}));
}

TEST_CASE("RenderGraph rejects invalid dependencies even after setup exports a resource")
{
    RenderGraph graph;
    RenderGraphTextureHandle texture;
    const RenderGraphPassHandle producer = graph.AddPass("Producer",
        [&](RenderGraph &rg)
        {
            texture = rg.CreateTexture("RollbackTexture", MakeColorTexture());
            rg.Write(texture, RenderGraphTextureUsage::RenderTarget);
        }, [](RenderGraph &) {});

    REQUIRE_ENGINE_FATAL(graph.AddPass("BrokenSetup",
        [&](RenderGraph &rg)
        {
            rg.Export(texture, RHITextureState::ShaderReadGraphics());
            rg.DependsOn({producer.index + 100});
        }, [](RenderGraph &) {}));

    // 违反 setup 阶段的调用约定会终止程序，不再承诺通过异常回滚。
}

TEST_CASE("Reading an imported resource does not by itself keep a pass alive")
{
    const RHITextureDesc desc{
        .width = 16,
        .height = 16,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled,
        .initialState = RHITextureState::ShaderReadGraphics(),
    };
    RenderGraph graph;
    const auto imported = graph.ImportTexture(
        "ImportedReadOnly", CreateRef<TestTexture>(desc),
        RHITextureState::ShaderReadGraphics(), RHITextureState::ShaderReadGraphics());
    const RenderGraphPassHandle reader = graph.AddPass("Reader",
        [imported](RenderGraph &rg)
        {
            rg.Read(imported, RenderGraphTextureUsage::ShaderResource);
        }, [](RenderGraph &) {});

    graph.Compile();
    REQUIRE(graph.IsPassCulled(reader));
}

TEST_CASE("RenderGraph validates declared usage against the RHI description")
{
    RenderGraph graph;
    REQUIRE_ENGINE_FATAL(graph.AddPass("BadUsage",
        [](RenderGraph &rg)
        {
            RHITextureDesc desc = MakeColorTexture();
            desc.usages = ImageUsageFlags::Sampled;
            const auto texture = rg.CreateTexture("SampleOnly", desc);
            rg.Write(texture, RenderGraphTextureUsage::RenderTarget);
        }, [](RenderGraph &) {}));
}

TEST_CASE("An unused reader after an exported producer is culled")
{
    RenderGraph graph;
    RenderGraphTextureHandle texture;
    const RenderGraphPassHandle producer = graph.AddPass("ExportProducer",
        [&](RenderGraph &rg)
        {
            texture = rg.CreateTexture("ExportedTexture", MakeColorTexture());
            rg.Write(texture, RenderGraphTextureUsage::RenderTarget);
            rg.Export(texture, RHITextureState::ShaderReadGraphics());
        }, [](RenderGraph &) {});
    const RenderGraphPassHandle unusedReader = graph.AddPass("UnusedReader",
        [&](RenderGraph &rg)
        {
            rg.Read(texture, RenderGraphTextureUsage::ShaderResource);
        }, [](RenderGraph &) {});

    graph.Compile();
    REQUIRE_FALSE(graph.IsPassCulled(producer));
    REQUIRE(graph.IsPassCulled(unusedReader));
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"ExportProducer"});
}

TEST_CASE("Storage resources may be declared read-only")
{
    RenderGraph graph;
    RenderGraphTextureHandle texture;
    graph.AddPass("StorageWriter",
        [&](RenderGraph &rg)
        {
            RHITextureDesc desc = MakeColorTexture();
            desc.usages |= ImageUsageFlags::Storage;
            texture = rg.CreateTexture("StorageTexture", desc);
            rg.Write(texture, RenderGraphTextureUsage::UnorderedAccess);
        }, [](RenderGraph &) {});
    const auto reader = graph.AddPass("StorageReader",
        [&](RenderGraph &rg)
        {
            rg.Read(texture, RenderGraphTextureUsage::UnorderedAccess);
            rg.SetSideEffect();
        }, [](RenderGraph &) {});

    REQUIRE_NOTHROW(graph.Compile());
    REQUIRE_FALSE(graph.IsPassCulled(reader));
}

TEST_CASE("A readback copy pass follows the texture producer and remains observable")
{
    RenderGraph graph;
    RenderGraphTextureHandle entityID;
    graph.AddPass("Geometry",
        [&](RenderGraph &rg)
        {
            RHITextureDesc desc = MakeColorTexture();
            desc.format = ImageFormat::R32UI;
            desc.usages = ImageUsageFlags::ColorAttachment | ImageUsageFlags::CopySource;
            entityID = rg.CreateTexture("EntityID", desc);
            rg.Write(entityID, RenderGraphTextureUsage::RenderTarget);
        }, [](RenderGraph &) {});

    const RHIBufferDesc bufferDesc{
        .size = sizeof(uint32),
        .usages = BufferUsageFlags::Dynamic | BufferUsageFlags::CPUAccessible |
                  BufferUsageFlags::CopyDestination,
    };
    const RenderGraphBufferHandle staging = graph.ImportBuffer(
        "EntityIDReadback.Buffer", CreateRef<TestBuffer>(bufferDesc),
        {RHIPipelineStage::TopOfPipeline, RHIAccessFlags::None}, RHIResourceState::HostRead());
    AddEnqueueCopyPass(graph, "EntityIDReadback::EnqueueCopy", entityID, staging,
                       {.textureX = 3, .textureY = 5, .width = 1, .height = 1});

    graph.Compile();
    REQUIRE(graph.GetExecutionOrder() ==
            std::vector<std::string>{"Geometry", "EntityIDReadback::EnqueueCopy"});
    REQUIRE(graph.GetLifetime(entityID).firstPass == 0);
    REQUIRE(graph.GetLifetime(entityID).lastPass == 1);
}

TEST_CASE("RenderGraph texture usages consistently validate capabilities and access modes")
{
    struct UsageCase { RenderGraphTextureUsage usage; ImageUsageFlags capability; RenderGraphAccess access; };
    const UsageCase cases[] = {
        {RenderGraphTextureUsage::ShaderResource, ImageUsageFlags::Sampled, RenderGraphAccess::Read},
        {RenderGraphTextureUsage::ShaderResourceCompute, ImageUsageFlags::Sampled, RenderGraphAccess::Read},
        {RenderGraphTextureUsage::UnorderedAccess, ImageUsageFlags::Storage, RenderGraphAccess::ReadWrite},
        {RenderGraphTextureUsage::RenderTarget, ImageUsageFlags::ColorAttachment, RenderGraphAccess::Write},
        {RenderGraphTextureUsage::DepthStencilRead, ImageUsageFlags::DepthAttachment, RenderGraphAccess::Read},
        {RenderGraphTextureUsage::DepthStencilWrite, ImageUsageFlags::DepthAttachment, RenderGraphAccess::Write},
        {RenderGraphTextureUsage::CopySource, ImageUsageFlags::CopySource, RenderGraphAccess::Read},
        {RenderGraphTextureUsage::CopyDestination, ImageUsageFlags::CopyDestination, RenderGraphAccess::Write},
        {RenderGraphTextureUsage::CopyDestination, ImageUsageFlags::Upload, RenderGraphAccess::Write},
        {RenderGraphTextureUsage::Present, ImageUsageFlags::None, RenderGraphAccess::Read},
    };
    for (const auto &item : cases)
    {
        INFO("Texture usage: " << static_cast<uint16>(item.usage));
        auto desc = MakeColorTexture();
        desc.usages = item.capability == ImageUsageFlags::None ? ImageUsageFlags::Sampled : item.capability;
        if (item.capability == ImageUsageFlags::DepthAttachment) desc.format = ImageFormat::DEPTH32F;
        RenderGraph graph;
        const auto texture = graph.ImportTexture("Imported", CreateRef<TestTexture>(desc),
            RHITextureState::ShaderReadGraphics(), RHITextureState::ShaderReadGraphics());
        graph.AddPass("Valid", [=](RenderGraph &rg) {
            if (item.access == RenderGraphAccess::Read) rg.Read(texture, item.usage);
            else if (item.access == RenderGraphAccess::Write) rg.Write(texture, item.usage);
            else rg.ReadWrite(texture, item.usage);
            rg.SetSideEffect();
        }, [](RenderGraph &) {});
        REQUIRE_NOTHROW(graph.Compile());
        if (item.access != RenderGraphAccess::ReadWrite)
        {
            RenderGraph invalid;
            const auto imported = invalid.ImportTexture("Imported", CreateRef<TestTexture>(desc),
                RHITextureState::ShaderReadGraphics(), RHITextureState::ShaderReadGraphics());
            REQUIRE_ENGINE_FATAL(invalid.AddPass("InvalidAccess", [=](RenderGraph &rg) {
                if (item.access == RenderGraphAccess::Read) rg.Write(imported, item.usage);
                else rg.Read(imported, item.usage);
            }, [](RenderGraph &) {}));
        }
        if (item.capability == ImageUsageFlags::None) continue;
        desc.usages = item.capability == ImageUsageFlags::Sampled
            ? ImageUsageFlags::ColorAttachment : ImageUsageFlags::Sampled;
        RenderGraph unsupported;
        const auto missing = unsupported.ImportTexture("MissingCapability", CreateRef<TestTexture>(desc),
            RHITextureState::ShaderReadGraphics(), RHITextureState::ShaderReadGraphics());
        REQUIRE_ENGINE_FATAL(unsupported.AddPass("InvalidCapability", [=](RenderGraph &rg) {
            if (item.access == RenderGraphAccess::Read) rg.Read(missing, item.usage);
            else if (item.access == RenderGraphAccess::Write) rg.Write(missing, item.usage);
            else rg.ReadWrite(missing, item.usage);
        }, [](RenderGraph &) {}));
    }
}

TEST_CASE("RenderGraph buffer usages consistently validate capabilities and access modes")
{
    struct UsageCase { RenderGraphBufferUsage usage; BufferUsageFlags capability; RenderGraphAccess access; };
    const UsageCase cases[] = {
        {RenderGraphBufferUsage::Vertex, BufferUsageFlags::VertexBuffer, RenderGraphAccess::Read},
        {RenderGraphBufferUsage::Index, BufferUsageFlags::IndexBuffer, RenderGraphAccess::Read},
        {RenderGraphBufferUsage::Uniform, BufferUsageFlags::UniformBuffer, RenderGraphAccess::Read},
        {RenderGraphBufferUsage::Storage, BufferUsageFlags::StorageBuffer, RenderGraphAccess::Read},
        {RenderGraphBufferUsage::Storage, BufferUsageFlags::StorageBuffer, RenderGraphAccess::Write},
        {RenderGraphBufferUsage::Storage, BufferUsageFlags::StorageBuffer, RenderGraphAccess::ReadWrite},
        {RenderGraphBufferUsage::Indirect, BufferUsageFlags::IndirectBuffer, RenderGraphAccess::Read},
        {RenderGraphBufferUsage::CopySource, BufferUsageFlags::CopySource, RenderGraphAccess::Read},
        {RenderGraphBufferUsage::CopyDestination, BufferUsageFlags::CopyDestination, RenderGraphAccess::Write},
    };
    for (const auto &item : cases)
    {
        INFO("Buffer usage: " << static_cast<uint16>(item.usage));
        const RHIBufferDesc desc{.size = 64, .usages = BufferUsageFlags::Dynamic | item.capability};
        RenderGraph graph;
        const auto buffer = graph.ImportBuffer("Imported", CreateRef<TestBuffer>(desc),
            RHIResourceState::HostRead(), RHIResourceState::HostRead());
        graph.AddPass("Valid", [=](RenderGraph &rg) {
            if (item.access == RenderGraphAccess::Read) rg.Read(buffer, item.usage);
            else if (item.access == RenderGraphAccess::Write) rg.Write(buffer, item.usage);
            else rg.ReadWrite(buffer, item.usage);
            rg.SetSideEffect();
        }, [](RenderGraph &) {});
        REQUIRE_NOTHROW(graph.Compile());
        if (item.usage != RenderGraphBufferUsage::Storage)
        {
            RenderGraph invalid;
            const auto imported = invalid.ImportBuffer("Imported", CreateRef<TestBuffer>(desc),
                RHIResourceState::HostRead(), RHIResourceState::HostRead());
            REQUIRE_ENGINE_FATAL(invalid.AddPass("InvalidAccess", [=](RenderGraph &rg) {
                if (item.access == RenderGraphAccess::Read) rg.Write(imported, item.usage);
                else rg.Read(imported, item.usage);
            }, [](RenderGraph &) {}));
        }
        RenderGraph unsupported;
        const auto missing = unsupported.CreateBuffer("MissingCapability", {.size = 64, .usages = BufferUsageFlags::Dynamic});
        REQUIRE_ENGINE_FATAL(unsupported.AddPass("InvalidCapability", [=](RenderGraph &rg) {
            if (item.access == RenderGraphAccess::Read) rg.Read(missing, item.usage);
            else if (item.access == RenderGraphAccess::Write) rg.Write(missing, item.usage);
            else rg.ReadWrite(missing, item.usage);
        }, [](RenderGraph &) {}));
    }
}

TEST_CASE("RenderGraph analysis retains buffer hazards and explicit dependencies through culling")
{
    RenderGraph graph;
    const auto buffer = graph.CreateBuffer("Storage", {.size = 64,
        .usages = BufferUsageFlags::Dynamic | BufferUsageFlags::StorageBuffer});
    const auto dependency = graph.AddPass("Dependency", [](RenderGraph &) {}, [](RenderGraph &) {});
    graph.AddPass("Initialize", [=](RenderGraph &rg) { rg.Write(buffer, RenderGraphBufferUsage::Storage); }, [](RenderGraph &) {});
    graph.AddPass("Read", [=](RenderGraph &rg) { rg.Read(buffer, RenderGraphBufferUsage::Storage); }, [](RenderGraph &) {});
    graph.AddPass("Update", [=](RenderGraph &rg) {
        rg.DependsOn(dependency);
        rg.ReadWrite(buffer, RenderGraphBufferUsage::Storage);
    }, [](RenderGraph &) {});
    graph.Export(buffer, RHIResourceState::HostRead());
    const auto unused = graph.AddPass("Unused", [](RenderGraph &) {}, [](RenderGraph &) {});
    graph.Compile();
    REQUIRE(graph.GetExecutionOrder() == std::vector<std::string>{"Dependency", "Initialize", "Read", "Update"});
    REQUIRE_FALSE(graph.IsPassCulled(dependency));
    REQUIRE(graph.IsPassCulled(unused));
    REQUIRE(graph.GetLifetime(buffer).firstPass == 1);
    REQUIRE(graph.GetLifetime(buffer).lastPass == 3);
}
