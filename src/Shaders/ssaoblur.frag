#version 460 core
out float FragColor;

in vec2 TexCoords;

uniform sampler2D ssaoInput;
uniform sampler2D gDepth;
uniform bool horizontal;
uniform float blurRadius;
uniform float depthThreshold;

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

const float gaussianWeights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

float viewZ(vec2 uv)
{
    float depth = texture(gDepth, uv).r;
    vec4 clipSpace = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 viewSpace = inverseProjection * clipSpace;
    return (viewSpace / viewSpace.w).z;
}

void main()
{
    vec2 texelSize = 1.0 / vec2(textureSize(ssaoInput, 0));
    float centerZ = viewZ(TexCoords);
    float centerAO = texture(ssaoInput, TexCoords).r;

    float sum = centerAO * gaussianWeights[0];
    float weightSum = gaussianWeights[0];
    vec2 axis = horizontal ? vec2(texelSize.x, 0.0) : vec2(0.0, texelSize.y);
    axis *= blurRadius;
    float sigma = max(depthThreshold, 1e-4);

    for (int i = 1; i <= 4; ++i)
    {
        vec2 offset = axis * float(i);
        for (int s = -1; s <= 1; s += 2)
        {
            vec2 sampleUV = TexCoords + offset * float(s);
            float sampleAO = texture(ssaoInput, sampleUV).r;
            float depthDiff = abs(centerZ - viewZ(sampleUV));
            float weight = gaussianWeights[i] * exp(-depthDiff / sigma);
            sum += sampleAO * weight;
            weightSum += weight;
        }
    }

    FragColor = sum / weightSum;
}
