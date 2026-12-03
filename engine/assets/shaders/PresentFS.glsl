#version 450 core
layout(location = 0) in vec2 v_TexCoord;
layout(location = 0) out vec4 o_Color;
uniform sampler2D uSceneColor;

void main()
{
    o_Color = texture(uSceneColor, v_TexCoord);
}
