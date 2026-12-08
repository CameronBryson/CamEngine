#version 460 core

layout (triangles) in;
layout (triangle_strip, max_vertices = 18) out;

uniform mat4 shadowMatrices[6];

in vec2 vUV[];

out vec4 FragPos;
out vec2 TexCoord;

void main()
{
    for (int face = 0; face < 6; face++)
    {
        for (int i = 0; i < 3; i++)
        {
            gl_Layer = face;
            FragPos = gl_in[i].gl_Position;
            TexCoord = vUV[i];
            gl_Position = shadowMatrices[face] * FragPos;
            EmitVertex();
        }
        EndPrimitive();
    }
}
