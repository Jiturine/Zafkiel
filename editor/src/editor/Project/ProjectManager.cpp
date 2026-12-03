#include "editor/Project/ProjectManager.h"

namespace Zafkiel 
{

Ref<Project> ProjectManager::OpenProject(const Path &path)
{
    auto project = Project::Load(path);
    if (project) instance->currentProject = project;
    return project;
}

}
