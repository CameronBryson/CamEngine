#version 460 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoords;
layout(location = 3) in vec3 aTangent;
layout(location = 4) in vec3 aBitangent;

layout(std140, binding = 0) uniform CameraBlock {
    vec4 cameraPos;
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    mat4 inverseView;
    mat4 inverseProjection;
    mat4 inverseViewProjection;
    mat4 previousView;
    mat4 previousProjection;
    mat4 previousViewProjection;
};

uniform mat4 model;
uniform mat4 previousModel;

layout(location = 0) out vec2 TexCoord;
layout(location = 1) out vec3 FragPos;
layout(location = 2) out mat3 TBN;
layout(location = 5) noperspective out vec2 CurrentNDC;
layout(location = 6) noperspective out vec2 PrevNDC;

void main()
{
    TexCoord = aTexCoords;
    FragPos = vec3(model * vec4(aPos, 1.0));

    mat3 normalMatrix = transpose(inverse(mat3(model)));
    vec3 N = normalize(normalMatrix * aNormal);
    vec3 T = normalMatrix * aTangent;
    if (dot(T, T) < 1e-8)
        T = abs(N.y) < 0.999 ? cross(N, vec3(0.0, 1.0, 0.0)) : cross(N, vec3(1.0, 0.0, 0.0));
    T = normalize(T - dot(T, N) * N);
    vec3 B = cross(N, T);
    if (dot(normalMatrix * aBitangent, B) < 0.0)
        B = -B;
    TBN = mat3(T, B, N);

    vec4 clip = viewProjection * vec4(FragPos, 1.0);
    vec3 prevWorld = vec3(previousModel * vec4(aPos, 1.0));
    vec4 prevClip = previousViewProjection * vec4(prevWorld, 1.0);

    CurrentNDC = clip.xy / clip.w;
    PrevNDC = prevClip.xy / prevClip.w;
    gl_Position = clip;
}
