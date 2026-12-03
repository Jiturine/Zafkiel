#include "editor/Function/UI/EditorDialogs.h"
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_error.h>

namespace Zafkiel
{
UnsavedDecision ShowUnsavedSceneDialog(SDL_Window *parent)
{
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "取消"}, {0, 1, "丢弃"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 2, "保存"}};
    SDL_MessageBoxData data{};
    data.flags = SDL_MESSAGEBOX_WARNING;
    data.window = parent;
    data.title = "未保存的场景";
    data.message = "当前场景已修改，是否保存后继续？";
    data.numbuttons = 3;
    data.buttons = buttons;
    int result = -1;
    if (!SDL_ShowMessageBox(&data, &result))
    {
        Log::Error("Cannot show save confirmation: {}", SDL_GetError());
        return UnsavedDecision::Cancel;
    }
    return result == 2 ? UnsavedDecision::Save : result == 1 ? UnsavedDecision::Discard : UnsavedDecision::Cancel;
}
}
