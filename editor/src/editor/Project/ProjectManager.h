#pragma once
#include "Core/Project/Project.h"

namespace Zafkiel 
{

class ProjectManager final 
{
  public:
    ProjectManager() = default;
    ~ProjectManager() = default;
    static void Init()
    {
        instance = new ProjectManager;
    }
    static void Destroy()
    {
        delete instance;
        instance = nullptr;
    }
    static ProjectManager &Instance() { return *instance; }
    
    static Ref<Project> OpenProject(const Path &path);
    
    static Ref<Project> GetCurrentProject() { return instance->currentProject; }
    static void SetCurrentProject(Ref<Project> project) { instance->currentProject = MoveTemp(project); }
    
  private:
    Ref<Project> currentProject;

    inline static ProjectManager *instance = nullptr;
};

}
