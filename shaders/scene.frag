#version 330 core
// 片元着色器：地毯 / 墙纸 / 天花板 / 灯管 / 出口牌 / 门 全部由数学函数实时生成
// 光照 = 环境光 + 多个点光源按距离衰减；雾 = 指数雾
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in float vMat;
in float vSeed;
in float vZone;

out vec4 FragColor;

uniform vec3  uCamPos;
uniform float uTime;
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform vec3  uAmbient;
uniform int   uNumLights;
uniform vec3  uLightPos[8];
uniform vec3  uLightColor[8];
uniform float uLightLevel[8];
uniform float uFigureAlpha;
uniform vec2  uRes;

// ----------------------------------------------------------------- 噪声
float hash11(float p)
{
    p = fract(p * 0.1031);
    p *= p + 33.33;
    p *= p + p;
    return fract(p);
}

float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float vnoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash12(i);
    float b = hash12(i + vec2(1.0, 0.0));
    float c = hash12(i + vec2(0.0, 1.0));
    float d = hash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p)
{
    float s = 0.0, a = 0.5;
    for (int k = 0; k < 4; ++k)
    {
        s += a * vnoise(p);
        p = p * 2.03 + 11.7;
        a *= 0.5;
    }
    return s;
}

// ----------------------------------------------------------------- 灯具闪烁
// 与 C++ 端同样的算法，保证发光面与点光源亮度一致
float badnessOf(float s, float zone)
{
    float b = 0.22 + 0.55 * hash11(s * 1.7);
    if (zone > 1.5) b = 0.85;
    else if (zone > 0.5) b = 0.55 + 0.35 * hash11(s * 1.7);
    return b;
}

float dimOf(float s, float zone)
{
    float d = 0.80 + 0.20 * hash11(s * 2.9);
    if (zone > 1.5) d *= 0.18;
    else if (zone > 0.5) d *= 0.70;
    return d;
}

float lampLevel(float seed, float t, float badness, float dim)
{
    float tt = t * 2.0 + seed * 7.0;
    float s = floor(tt);
    float f = smoothstep(0.35, 1.0, fract(tt));
    float a = hash11(s * 1.31 + seed * 0.77);
    float b = hash11((s + 1.0) * 1.31 + seed * 0.77);
    float n = mix(a, b, f);
    float thr = mix(0.06, 0.62, badness);
    float deep = mix(0.55, 0.03, badness);
    float k = smoothstep(thr * 0.75, thr, n);
    float shimmer = 1.0 - 0.05 * (0.5 + 0.5 * sin(t * 47.0 + seed * 31.0));
    return dim * mix(deep, 1.0, k) * shimmer;
}

// ----------------------------------------------------------------- 分区色调
vec3 zoneTint(float z)
{
    if (z > 1.5) return vec3(0.60, 0.70, 0.80);   // 失明区：偏冷
    if (z > 0.5) return vec3(0.98, 0.52, 0.44);   // 维护区：偏红
    return vec3(1.00, 0.93, 0.70);                // 常规区：发黄
}

// ----------------------------------------------------------------- 地毯
vec3 carpetColor(vec3 wp, float zone, out float spec)
{
    vec2 q = wp.xz;
    float tileId = hash12(floor(q / 0.5));
    float fiber = fbm(q * 9.0);
    float weave = 0.5 + 0.5 * sin(q.x * 88.0) * sin(q.y * 88.0);

    vec3 base = vec3(0.30, 0.255, 0.135);
    base *= 0.84 + 0.30 * tileId;
    base *= 0.82 + 0.30 * fiber;
    base *= 0.94 + 0.06 * weave;

    // 潮斑：大片低频噪声压暗，并让地面产生一点反光
    float wet = smoothstep(0.52, 0.80, fbm(q * 0.13 + 3.1));
    float wet2 = smoothstep(0.62, 0.86, fbm(q * 0.42 + 17.0));
    base = mix(base, base * vec3(0.40, 0.42, 0.44), wet * 0.85);
    base = mix(base, base * vec3(0.55, 0.55, 0.52), wet2 * 0.5);
    spec = 0.10 + 0.75 * wet;

    // 长期积灰的暗边
    base *= 0.92 + 0.08 * vnoise(q * 2.3);
    if (zone > 1.5) base *= vec3(0.70, 0.78, 0.85);
    else if (zone > 0.5) base *= vec3(1.05, 0.80, 0.76);
    return base;
}

// ----------------------------------------------------------------- 墙纸
vec3 wallpaperColor(vec3 wp, float zone, out float spec)
{
    float u = (abs(vNormal.x) > 0.5) ? wp.z : wp.x;
    float v = wp.y;
    float stripe = 0.5 + 0.5 * sin(u * 11.0);
    float fine = 0.5 + 0.5 * sin(u * 47.0);
    float grain = fbm(vec2(u * 2.6, v * 2.6));

    vec3 base = vec3(0.46, 0.40, 0.19);
    base *= 0.90 + 0.14 * stripe;
    base *= 0.95 + 0.07 * fine;
    base *= 0.88 + 0.22 * grain;
    spec = 0.04;

    // 腰线
    float rail = smoothstep(0.035, 0.0, abs(v - 1.02));
    base *= 1.0 - 0.45 * rail;

    // 踢脚线：靠近地面的深色带
    base = mix(base, vec3(0.16, 0.14, 0.09), smoothstep(0.22, 0.02, v) * 0.85);

    // 从地面往上爬的潮气
    float grime = smoothstep(0.9, 0.0, v) * 0.55;
    base *= 1.0 - grime * (0.35 + 0.45 * fbm(vec2(u * 1.9, v * 5.0)));
    // 水渍
    float damp = smoothstep(0.60, 0.88, fbm(vec2(u * 0.9, v * 1.1) + 5.0));
    base = mix(base, base * vec3(0.62, 0.60, 0.52), damp * 0.7);

    if (zone > 1.5) base *= vec3(0.66, 0.74, 0.84);
    else if (zone > 0.5) base *= vec3(1.05, 0.78, 0.72);
    return base;
}

// ----------------------------------------------------------------- 天花板
vec3 ceilingColor(vec3 wp, float zone, out float spec)
{
    vec2 q = wp.xz / 0.62;
    vec2 f = fract(q);
    float seam = smoothstep(0.03, 0.0, min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y)));
    float e = 0.5 + 0.5 * sin(q.x * 61.0) * sin(q.y * 61.0);
    vec3 base = vec3(0.30, 0.29, 0.235);
    base *= 0.94 + 0.10 * e;
    base *= 1.0 - 0.55 * seam;
    spec = 0.03;

    // 天花板上的水渍圈
    float stain = smoothstep(0.55, 0.85, fbm(wp.xz * 0.22 + 7.7));
    vec3 stainCol = vec3(0.24, 0.17, 0.08);
    base = mix(base, stainCol, stain * 0.9);
    // 霉点
    float mold = step(0.975, hash12(floor(wp.xz * 6.0)));
    base = mix(base, vec3(0.10, 0.10, 0.07), mold * 0.8);

    if (zone > 1.5) base *= vec3(0.60, 0.68, 0.78);
    else if (zone > 0.5) base *= vec3(1.02, 0.80, 0.74);
    return base;
}

// ----------------------------------------------------------------- 灯管 / 出口牌 / 门
vec3 lampEmission(vec3 wp, float zone)
{
    float lvl = lampLevel(vSeed, uTime, badnessOf(vSeed, zone), dimOf(vSeed, zone));
    vec3 c = vec3(1.00, 0.96, 0.82);
    if (zone > 1.5) c = vec3(0.55, 0.72, 0.86);
    else if (zone > 0.5) c = vec3(1.00, 0.30, 0.22);

    // 灯管两端偏暗、管内有轻微的亮度起伏
    float ends = smoothstep(0.0, 0.14, min(vUV.x, 1.0 - vUV.x));
    float body = 0.72 + 0.28 * (0.5 + 0.5 * sin(vUV.x * 24.0 + uTime * 2.0));
    float fall = ends * (0.35 + 0.65 * body);
    return c * lvl * (1.1 + 2.1 * fall);
}

vec3 exitSign(vec3 wp)
{
    vec2 uv = vUV;
    // 背景板
    vec3 col = vec3(0.02, 0.10, 0.05);
    // 向右的箭头
    float shaft = step(0.16, uv.x) * step(uv.x, 0.58) * step(0.44, uv.y) * step(uv.y, 0.56);
    float head = step(0.58, uv.x) * step(uv.x, 0.84) * step(abs(uv.y - 0.5), (0.84 - uv.x) * 1.05);
    float m = max(shaft, head);
    vec3 glyph = vec3(0.55, 1.0, 0.66);
    col = mix(col, glyph, m);
    // 灯箱自身的辉光与老化
    float glow = 0.85 + 0.15 * sin(uTime * 3.0 + vSeed * 9.0);
    col *= glow * 1.55;
    return col;
}

vec3 doorColor(vec3 wp, out float spec)
{
    float u = (abs(vNormal.x) > 0.5) ? wp.z : wp.x;
    float v = wp.y;
    float grain = fbm(vec2(u * 6.0, v * 22.0));
    vec3 base = vec3(0.13, 0.105, 0.07) * (0.75 + 0.5 * grain);
    // 门板上的凹槽
    float panelV = step(0.35, v) * step(v, 0.75);
    float panelU = step(0.25, fract(u * 0.9)) * step(fract(u * 0.9), 0.85);
    base *= 1.0 - 0.25 * panelV * panelU;
    spec = 0.10;
    return base;
}

// ----------------------------------------------------------------- 主函数
void main()
{
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorld);
    float dist = length(uCamPos - vWorld);
    float specStrength = 0.0;
    vec3 albedo = vec3(0.0);
    vec2 uv = vUV;

    int mat = int(vMat + 0.5);
    float alpha = 1.0;

    if (mat == 0)
    {
        albedo = carpetColor(vWorld, vZone, specStrength);
    }
    else if (mat == 1)
    {
        albedo = wallpaperColor(vWorld, vZone, specStrength);
    }
    else if (mat == 2)
    {
        albedo = ceilingColor(vWorld, vZone, specStrength);
    }
    else if (mat == 3)
    {
        // 发光灯管：直接输出自发光，同时仍接受雾
        vec3 e = lampEmission(vWorld, vZone);
        float fog = 1.0 - exp(-uFogDensity * dist * 0.75);
        FragColor = vec4(mix(e, uFogColor * 1.1, clamp(fog, 0.0, 1.0)), 1.0);
        return;
    }
    else if (mat == 4)
    {
        vec3 e = exitSign(vWorld);
        float fog = 1.0 - exp(-uFogDensity * dist * 0.8);
        FragColor = vec4(mix(e, uFogColor, clamp(fog, 0.0, 0.9)), 1.0);
        return;
    }
    else if (mat == 5)
    {
        // 人影：纯黑剪影，只受雾影响
        float fog = 1.0 - exp(-uFogDensity * dist);
        vec3 col = mix(vec3(0.012, 0.011, 0.013), uFogColor, clamp(fog, 0.0, 1.0) * 0.92);
        FragColor = vec4(col, uFigureAlpha);
        return;
    }
    else if (mat == 6)
    {
        albedo = doorColor(vWorld, specStrength);
    }
    else
    {
        // mat 7：空腔 / 边框，近乎全黑
        float fog = 1.0 - exp(-uFogDensity * dist);
        FragColor = vec4(mix(vec3(0.008), uFogColor * 0.8, clamp(fog, 0.0, 0.85)), 1.0);
        return;
    }

    // ---- 光照 ----
    vec3 tint = zoneTint(vZone);
    vec3 lit = uAmbient * tint * albedo * (0.55 + 0.45 * clamp(N.y * 0.5 + 0.5, 0.0, 1.0));

    for (int i = 0; i < 8; ++i)
    {
        if (i >= uNumLights) break;
        vec3 d = uLightPos[i] - vWorld;
        float dl = length(d);
        if (dl < 0.0001) dl = 0.0001;
        vec3 L = d / dl;
        // 灯管是面光源：稍微软化法线方向的衰减
        float ndl = clamp(dot(N, L) * 0.85 + 0.15, 0.0, 1.0);
        float atten = 1.0 / (1.0 + 0.10 * dl + 0.035 * dl * dl);
        vec3 radiance = uLightColor[i] * uLightLevel[i] * atten;
        lit += albedo * radiance * ndl;
        // 地毯湿处 / 墙纸的轻微高光
        vec3 H = normalize(L + V);
        float sp = pow(max(dot(N, H), 0.0), 28.0) * specStrength;
        lit += radiance * sp * 0.55;
    }

    // ---- 指数雾 ----
    float fogF = 1.0 - exp(-uFogDensity * dist);
    vec3 fogCol = uFogColor * ((vZone > 1.5) ? 0.30 : 1.0);
    vec3 col = mix(lit, fogCol, clamp(fogF, 0.0, 1.0));

    // ---- 暗角 + 轻微颗粒 ----
    vec2 sp = gl_FragCoord.xy / uRes;
    float vig = smoothstep(0.95, 0.30, length(sp - vec2(0.5)) * 1.32);
    col *= mix(0.55, 1.0, vig);
    float grain = hash12(gl_FragCoord.xy + fract(uTime) * 137.0) - 0.5;
    col += grain * 0.022;

    FragColor = vec4(max(col, vec3(0.0)), alpha);
}