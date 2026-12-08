#version 330 core
// 小地图顶点着色器：坐标已经是 NDC，直接透传
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec3 aColor;

out vec3 vColor;

void main()
{
    vColor = aColor;
    gl_Position = vec4(aPos, 0.0, 1.0);
}