#version 460 core
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D hdrBuffer;
uniform float threshold;
uniform float softThreshold;

float getLuminance(vec3 color)
{
    return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

void main()
{
    vec3 hdrColor = texture(hdrBuffer, TexCoords).rgb;
    float brightness = getLuminance(hdrColor);
    float softness = smoothstep(threshold, threshold + softThreshold, brightness);
    FragColor = vec4(hdrColor * softness, 1.0);
}
