#include "Function/Render/Renderer.h"
#include "Core/Async/TaskGraph.h"
#include "Core/Async/Fence.h"
#include <SDL3/SDL.h>

namespace Zafkiel::Tests
{
void ValidateTemporalAAGPU();
void ValidateGeometryTemporalGPU();
void ValidateSceneRendererGPU();
void ValidateTextureViewsGPU();
void ValidatePresentPassGPU();
}

int main(int argc,char **argv)
{
    using namespace Zafkiel;
    if (argc!=2 || (std::string_view(argv[1])!="--opengl" && std::string_view(argv[1])!="--vulkan")) return 1;
    const auto api=std::string_view(argv[1])=="--vulkan"?GraphicsAPI::Vulkan:GraphicsAPI::OpenGL;
    if (!SDL_Init(SDL_INIT_VIDEO)) { Log::Error("SDL GPU test initialization failed: {}",SDL_GetError()); return 1; }
    auto *window=SDL_CreateWindow("GPU integration",16,16,SDL_WINDOW_HIDDEN|(api==GraphicsAPI::Vulkan?SDL_WINDOW_VULKAN:0));
    if (!window) { Log::Error("GPU test window failed: {}",SDL_GetError()); SDL_Quit(); return 1; }
    TaskGraph::Init();
    Renderer::Init(api);
    Tests::ValidateSceneRendererGPU();
    Fence complete;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread,[&] {
        Tests::ValidateTextureViewsGPU();
        Tests::ValidateTemporalAAGPU();
        Tests::ValidateGeometryTemporalGPU();
        Tests::ValidatePresentPassGPU();
        GlobalRHI->WaitIdle();
        complete.Signal();
    });
    complete.Wait();
    Renderer::Destroy();
    TaskGraph::Destroy();
    SDL_DestroyWindow(window);
    SDL_Quit();
    Log::Info("Render GPU integration tests passed");
    return 0;
}
