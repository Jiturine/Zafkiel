#include "Function/RHI/Backends/OpenGL/OpenGLRHI.h"
#include "Function/RHI/Backends/OpenGL/OpenGLFrameBuffer.h"
#include "Function/RHI/Backends/OpenGL/OpenGLTexture.h"
#include "Function/RHI/Backends/OpenGL/OpenGLBuffer.h"
#include "Function/RHI/Backends/OpenGL/OpenGLShader.h"
#include "Function/RHI/Backends/OpenGL/OpenGLPipeline.h"
#include "Function/RHI/Backends/OpenGL/OpenGLViewport.h"
#include "Function/RHI/ShaderCompiler/GlslCompiler.h"
#include "Function/RHI/ShaderCompiler/SpirvReflection.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

namespace Zafkiel
{

static constexpr uint32 GlobalMaterialBindingBase = 0;
static constexpr uint32 PipelineMaterialBindingBase = 16;
static constexpr uint32 SurfaceMaterialBindingBase = 32;
static constexpr uint32 ObjectShaderMaterialBindingBase = 48;

OpenGLRHI::OpenGLRHI()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    dummyWindow = SDL_CreateWindow("Dummy Window", 1, 1, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!dummyWindow)
        Log::Fatal("{}", std::format("Could not create the OpenGL bootstrap window: {}", SDL_GetError()));

    glContext = SDL_GL_CreateContext(dummyWindow);
    if (!glContext)
    {
        SDL_DestroyWindow(dummyWindow);
        dummyWindow = nullptr;
        Log::Fatal("{}", std::format("Could not create an OpenGL context: {}", SDL_GetError()));
    }

    if (!SDL_GL_MakeCurrent(dummyWindow, glContext))
    {
        SDL_GL_DestroyContext(glContext);
        SDL_DestroyWindow(dummyWindow);
        glContext = nullptr;
        dummyWindow = nullptr;
        Log::Fatal("{}", std::format("Could not activate the OpenGL context: {}", SDL_GetError()));
    }

    if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress))
    {
        SDL_GL_DestroyContext(glContext);
        SDL_DestroyWindow(dummyWindow);
        glContext = nullptr;
        dummyWindow = nullptr;
        Log::Fatal("Failed to initialize glad");
    }

    // 让环境立方体贴图的跨面线性过滤行为与 Vulkan 一致。
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    Log::Info("OpenGL Info:");
    Log::Info("  Vendor: {}", (const char *)glGetString(GL_VENDOR));
    Log::Info("  Renderer: {}", (const char *)glGetString(GL_RENDERER));
    Log::Info("  Version: {}", (const char *)glGetString(GL_VERSION));

    // 只启用错误和警告，禁用详细信息
    glEnable(GL_DEBUG_OUTPUT);
    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_LOW, 0, nullptr, GL_FALSE);
    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_MEDIUM, 0, nullptr, GL_FALSE);

    glDebugMessageCallback([](GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar *message, const void *userParam) {
        if (severity == GL_DEBUG_SEVERITY_HIGH) {
            Log::Error("OpenGL Debug: {}", message);
        }
    }, nullptr);

    frameBufferManager = CreateScope<OpenGLFrameBufferManager>();

    graphicsContext = CreateScope<OpenGLGraphicsContext>(*this);
}

OpenGLRHI::~OpenGLRHI()
{
    graphicsContext.reset();
    frameBufferManager.reset();
    if (glContext)
        SDL_GL_DestroyContext(glContext);
    if (dummyWindow)
        SDL_DestroyWindow(dummyWindow);
}

Ref<RHIBuffer> OpenGLRHI::CreateBuffer(RHICommandList &RHICmdList, const RHIBufferDesc &desc, const void *data) 
{
    return CreateRef<OpenGLBuffer>(desc, data);
}

Ref<RHITexture> OpenGLRHI::CreateTexture(RHICommandList &RHICmdList, const RHITextureDesc &desc, Buffer data) 
{
    return CreateRef<OpenGLTexture>(*this, desc, data);
}

Ref<RHITexture> OpenGLRHI::CreateTextureView(RHITexture *texture, const RHITextureViewDesc &desc)
{
    return CreateRef<OpenGLTextureView>(*this, static_cast<OpenGLTextureBase *>(texture), desc);
}

Ref<RHIGraphicsPipeline> OpenGLRHI::CreateGraphicsPipeline(const RHIGraphicsPipelineDesc &desc)
{
    return CreateRef<OpenGLGraphicsPipeline>(desc);
}

Ref<RHIComputePipeline> OpenGLRHI::CreateComputePipeline(const RHIComputePipelineDesc &desc)
{
    return CreateRef<OpenGLComputePipeline>(desc);
}

Ref<RHIVertexShader> OpenGLRHI::CreateVertexShader(const Path &path)
{
    std::string source = FileSystem::ReadText(FileSystem::ResolveEngineAssetPath(path));

    GlslCompiler compiler(FileSystem::ResolveEngineAssetPath(path).parent_path());

    ScopedBuffer code = compiler.Compile(source, GraphicsAPI::OpenGL, ShaderType::Vertex, path.filename().stem().string());

    auto reflection = compiler.GetReflection();

    auto shaderResourceTable = reflection->GetShaderResourceTable();

    return CreateRef<OpenGLVertexShader>(code, MoveTemp(shaderResourceTable));
}

Ref<RHIFragmentShader> OpenGLRHI::CreateFragmentShader(const Path &path)
{
    std::string source = FileSystem::ReadText(FileSystem::ResolveEngineAssetPath(path));

    GlslCompiler compiler(FileSystem::ResolveEngineAssetPath(path).parent_path());

    ScopedBuffer code = compiler.Compile(source, GraphicsAPI::OpenGL, ShaderType::Fragment, path.filename().stem().string());

    auto reflection = compiler.GetReflection();

    auto shaderResourceTable = reflection->GetShaderResourceTable();

    return CreateRef<OpenGLFragmentShader>(code, MoveTemp(shaderResourceTable));
}

Ref<RHIComputeShader> OpenGLRHI::CreateComputeShader(const Path &path)
{
    const std::string source = FileSystem::ReadText(FileSystem::ResolveEngineAssetPath(path));
    GlslCompiler compiler(FileSystem::ResolveEngineAssetPath(path).parent_path());
    ScopedBuffer code = compiler.Compile(
        source, GraphicsAPI::OpenGL, ShaderType::Compute, path.filename().stem().string());
    return CreateRef<OpenGLComputeShader>(code, compiler.GetReflection()->GetShaderResourceTable());
}

Ref<RHIViewport> OpenGLRHI::CreateViewport(PlatformWindow *window)
{
    return CreateRef<OpenGLViewport>(*this, window);
}

Ref<DynamicUniformBufferContent> OpenGLRHI::CreateDynamicUniformBufferContent(uint32 maxSize, const ShaderReflection::UniformBlock *uniformBlock) 
{
    int alignment;
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);
    return CreateRef<DynamicUniformBufferContent>(maxSize, uniformBlock, alignment);
}

}
