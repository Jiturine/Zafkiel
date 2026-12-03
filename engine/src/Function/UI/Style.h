#pragma once

#include "Function/Render/Font.h"
#include "Function/UI/Brush.h"
#include "Function/UI/Slot.h"

namespace Zafkiel
{

struct BoxStyle
{
    Brush background;
    Padding contentPadding;
    vec2 minimumSize = vec2(0.0f);
    Brush border;
    float borderWidth = 0.0f;
};

struct SplitterStyle
{
    Brush normal = Brush::Solid(vec4(0.12f, 0.13f, 0.16f, 1.0f));
    Brush hovered = Brush::Solid(vec4(0.28f, 0.32f, 0.40f, 1.0f));
    Brush resizing = Brush::Solid(vec4(0.12f, 0.42f, 0.68f, 1.0f));
    float handleSize = 5.0f;
    float hitDetectionSize = 10.0f;
};

struct ExpandableAreaStyle
{
    vec4 indicatorColor = vec4(0.8f, 0.82f, 0.86f, 1);
};

struct ButtonStyle
{
    Brush normal;
    Brush hovered;
    Brush pressed;
    Brush disabled;

    Padding contentPadding;
    Padding pressedContentPadding;
    vec2 minimumSize = vec2(0.0f);
};

struct CheckBoxStateStyle
{
    Brush normal;
    Brush hovered;
    Brush pressed;
    Brush disabled;
};

struct CheckBoxStyle
{
    CheckBoxStateStyle unchecked;
    CheckBoxStateStyle checked;
    CheckBoxStateStyle undetermined;

    Padding contentPadding;
    vec2 indicatorSize = vec2(16.0f);
    float indicatorContentSpacing = 6.0f;
    vec2 minimumSize = vec2(0.0f);
};

struct TextStyle
{
    Ref<Font> font;
    float fontSize = 16.0f;
    vec3 color = vec3(1.0f);
    bool wrap = false;
    float wrapWidth = 100.0f;
};

struct EditableTextBoxStyle
{
    Brush normal;
    Brush hovered;
    Brush focused;
    Brush disabled;

    TextStyle text;
    Padding contentPadding;
    vec2 minimumSize = vec2(100.0f, 0.0f);
};

}
