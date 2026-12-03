#pragma once
#include "editor/Project/EditorProjectSession.h"

struct SDL_Window;

namespace Zafkiel
{
// 失败或关闭弹窗都视为取消，绝不隐式保存或丢弃场景。
UnsavedDecision ShowUnsavedSceneDialog(SDL_Window *parent);
}
