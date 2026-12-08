#version 460 core

in vec2 TexCoord;

uniform sampler2D cutoutMap;
uniform int useCutout;
uniform float alphaCutoff;

void main()
{
    if (useCutout != 0 && texture(cutoutMap, TexCoord).a < alphaCutoff)
        discard;
}
