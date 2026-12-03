#pragma once
#include "Core/Application/Layer.h"
#include "Core/Async/Fence.h"

namespace Zafkiel
{

class Application : public Singleton<Application, false>
{
  public:
    virtual ~Application() = default;
    void PushLayer(Ref<Layer> layer);
    void Run();
    void Exit(int code = 0) { running = false; exitRequested = true; exitCode = code; }
    int GetExitCode() const { return exitCode; }
    std::vector<Ref<Layer>> layers;

    bool running = false;

  private:
    bool exitRequested = false;
    int exitCode = 0;
};
}
