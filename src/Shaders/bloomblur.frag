#version 460 core
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D image;
uniform bool horizontal;
uniform float scatteringCoefficient; // Controls how much light spreads
uniform int kernelSize; // Dynamic kernel size based on brightness

// Physically-based Gaussian function
float gaussian(float x, float strength)
{
    // 2.506628 = sqrt(2*PI)
    return exp(-(x*x) / (2.0 * strength*strength)) / (strength * 2.506628);
}

void main()
{
    vec2 texSize = textureSize(image, 0);
    vec2 texelSize = 1.0 / texSize;
    vec3 result = vec3(0.0);
    float totalWeight = 0.0;
    
    // Sample center pixel to determine blur radius
    vec3 centerColor = texture(image, TexCoords).rgb;
    float centerBrightness = max(dot(centerColor, vec3(0.2126, 0.7152, 0.0722)), 0.01);
    
    // Stronger blur for brighter pixels - physically based light scattering
    float blurRadius = clamp(10.0 * centerBrightness * scatteringCoefficient, 0.5, 20.0);
    
    // samples stays within maxKernel so i + samples fits in 2 * maxKernel + 1.
    const int maxKernel = 31;
    int samples = max(3, min(min(kernelSize, maxKernel), int(blurRadius * 2.0) + 1));
    float weights[2 * maxKernel + 1];
    for(int i = -samples; i <= samples; i++) {
        weights[i + samples] = gaussian(float(i), blurRadius);
    }
    
    // Perform physically-based blur with texture prefetch
    if(horizontal) {
        // Prefetch approach - batch texture fetches (4 at a time)
        for(int i = -samples; i <= samples; i += 4) {
            // Prefetch 4 textures (or fewer at the edges)
            vec3 color1 = i <= samples ? texture(image, TexCoords + vec2(texelSize.x * float(i), 0.0)).rgb : vec3(0.0);
            vec3 color2 = i+1 <= samples ? texture(image, TexCoords + vec2(texelSize.x * float(i+1), 0.0)).rgb : vec3(0.0);
            vec3 color3 = i+2 <= samples ? texture(image, TexCoords + vec2(texelSize.x * float(i+2), 0.0)).rgb : vec3(0.0);
            vec3 color4 = i+3 <= samples ? texture(image, TexCoords + vec2(texelSize.x * float(i+3), 0.0)).rgb : vec3(0.0);
            
            // Process each sample after prefetching
            if(i <= samples) {
                float w1 = weights[i + samples];
                result += color1 * w1;
                totalWeight += w1;
            }
            
            if(i+1 <= samples) {
                float w2 = weights[i+1 + samples];
                result += color2 * w2;
                totalWeight += w2;
            }
            
            if(i+2 <= samples) {
                float w3 = weights[i+2 + samples];
                result += color3 * w3;
                totalWeight += w3;
            }
            
            if(i+3 <= samples) {
                float w4 = weights[i+3 + samples];
                result += color4 * w4;
                totalWeight += w4;
            }
        }
    }
    else {
        // Prefetch approach - batch texture fetches (4 at a time)
        for(int i = -samples; i <= samples; i += 4) {
            // Prefetch 4 textures (or fewer at the edges)
            vec3 color1 = i <= samples ? texture(image, TexCoords + vec2(0.0, texelSize.y * float(i))).rgb : vec3(0.0);
            vec3 color2 = i+1 <= samples ? texture(image, TexCoords + vec2(0.0, texelSize.y * float(i+1))).rgb : vec3(0.0);
            vec3 color3 = i+2 <= samples ? texture(image, TexCoords + vec2(0.0, texelSize.y * float(i+2))).rgb : vec3(0.0);
            vec3 color4 = i+3 <= samples ? texture(image, TexCoords + vec2(0.0, texelSize.y * float(i+3))).rgb : vec3(0.0);
            
            // Process each sample after prefetching
            if(i <= samples) {
                float w1 = weights[i + samples];
                result += color1 * w1;
                totalWeight += w1;
            }
            
            if(i+1 <= samples) {
                float w2 = weights[i+1 + samples];
                result += color2 * w2;
                totalWeight += w2;
            }
            
            if(i+2 <= samples) {
                float w3 = weights[i+2 + samples];
                result += color3 * w3;
                totalWeight += w3;
            }
            
            if(i+3 <= samples) {
                float w4 = weights[i+3 + samples];
                result += color4 * w4;
                totalWeight += w4;
            }
        }
    }
    
    // Normalize with safety check
    result = totalWeight > 0.0 ? result / totalWeight : vec3(0.0);
    
    FragColor = vec4(result, 1.0);
}
