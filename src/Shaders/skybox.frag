#version 460 core
in vec3 TexCoords;
out vec4 FragColor;
uniform samplerCube skybox;
uniform float iblIntensity;
void main()
{
    vec3 radiance = texture(skybox, TexCoords).rgb * iblIntensity;
    FragColor = vec4(min(radiance, vec3(65504.0)), 1.0);
}
