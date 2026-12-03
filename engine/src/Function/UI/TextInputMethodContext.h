#pragma once
#include "Platform/Input/TextInput.h"

namespace Zafkiel
{

class TextInputMethodContext
{
  public:
    virtual ~TextInputMethodContext() = default;

    virtual void OnTextComposition(const TextCompositionEvent &event) = 0;

    virtual TextInputArea GetTextInputArea() const = 0;
};

}
