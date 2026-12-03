#pragma once
#include "Function/Render/Camera.h"

namespace Zafkiel
{
class EditorCamera final : public Camera
{
  public:
    void Update(float timestep);
    void SetMoveSpeed(float speed) { moveSpeed = speed; }

  private:
    float moveSpeed = 10.0f;
};
}
