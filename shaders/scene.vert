#version 330 core
// 顶点着色器：只做世界变换，所有纹理细节都在片元里用程序化函数生成
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;
layout (location = 3) in float aMat;
layout (location = 4) in float aSeed;
layout (location = 5) in float aZone;

uniform mat4 uViewProj;
uniform mat4 uModel;

out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out float vMat;
out float vSeed;
out float vZone;

void main()
{
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorld  = wp.xyz;
    vNormal = mat3(uModel) * aNormal;
    vUV     = aUV;
    vMat    = aMat;
    vSeed   = aSeed;
    vZone   = aZone;
    gl_Position = uViewProj * wp;
}