#version 460 core

in vec4 FragPos;
in vec2 TexCoord;

uniform vec3 lightPos;
uniform float far_plane;
uniform sampler2D cutoutMap;
uniform int useCutout;
uniform float alphaCutoff;

void main()
{
    if (useCutout != 0 && texture(cutoutMap, TexCoord).a < alphaCutoff)
        discard;

    float lightDistance = length(FragPos.xyz - lightPos);
    lightDistance = lightDistance / far_plane;
    gl_FragDepth = lightDistance;
}
