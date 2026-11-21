#ifndef COMMON_GLSL
#define COMMON_GLSL

#ifndef SHADER_STAGE
    #define SHADER_STAGE vertex
    #pragma shader_stage(vertex)
    void main() {}
#endif

#include "Common/Common.h"
#include "Common/Constants.glsl"

#define GetPos(cam) (vec3(cam.invView[3]))

#define GetDir(cam) (-vec3(cam.invView[2]))

vec3 RemapToUnit(vec3 value, float inMin, float inMax)
{
    return clamp((value - inMin) / (inMax - inMin), 0.0, 1.0);
}

vec2 BaryLerp(vec2 a, vec2 b, vec2 c, vec3 baryCoord)
{
    return a * baryCoord.x + b * baryCoord.y + c * baryCoord.z;
}

vec3 BaryLerp(vec3 a, vec3 b, vec3 c, vec3 baryCoord)
{
    return a * baryCoord.x + b * baryCoord.y + c * baryCoord.z;
}

vec4 BaryLerp(vec4 a, vec4 b, vec4 c, vec3 baryCoord)
{
    return a * baryCoord.x + b * baryCoord.y + c * baryCoord.z;
}

vec3 BaryLerp(vec3 a, vec3 b, vec3 c, vec3 d, vec4 baryCoord)
{
    return a * baryCoord.x + b * baryCoord.y + c * baryCoord.z + d * baryCoord.w;
}

vec4 TransformTangent(mat3 transform, vec4 tangent)
{
    const vec3 direction = transform * tangent.xyz;
    const float handedness = tangent.w * sign(determinant(transform));

    return vec4(direction, handedness);
}

mat3 GetTBN(vec3 N, vec4 T)
{
    N = normalize(N);

    T.xyz = T.xyz - dot(T.xyz, N) * N;

    if (dot(T.xyz, T.xyz) < EPSILON)
    {
        T.xyz = cross(abs(N.z) < 0.999 ? UNIT_Z : UNIT_Y, N);
    }

    T.xyz = normalize(T.xyz);

    const vec3 B = cross(N, T.xyz) * (T.w < 0.0 ? -1.0 : 1.0);

    return mat3(T.xyz, B, N);
}

mat3 GetTBN(vec3 N)
{
    const float s = N.z >= 0.0 ? 1.0 : -1.0;
    const float a = -1.0 / (s + N.z);
    const float b = N.x * N.y * a;
    
    vec3 T = vec3(1 + s * a * N.x * N.x, s * b, -s * N.x);
    vec3 B = vec3(b,  s + a * N.y * N.y, -N.y);

    return mat3(T, B, N);
}

vec3 TangentToWorld(vec3 v, mat3 TBN)
{
    return TBN * v;
}

vec3 WorldToTangent(vec3 v, mat3 TBN)
{
    return v * TBN;
}

float CosThetaWorld(vec3 N, vec3 v)
{
    return max(dot(N, v), 0.0);
}

float CosThetaTangent(vec3 v)
{
    return max(v.z, 0.0);
}

vec3 ToSrgb(vec3 linear)
{
    const vec3 higher = vec3(1.055) * pow(linear, vec3(1.0 / 2.4)) - vec3(0.055);
    const vec3 lower = linear * vec3(12.92);

    return mix(higher, lower, lessThan(linear, vec3(0.0031308)));
}

vec3 ToLinear(vec3 srgb)
{
    const vec3 higher = pow((srgb + vec3(0.055)) / vec3(1.055), vec3(2.4));
    const vec3 lower = srgb / vec3(12.92);

    return mix(higher, lower, lessThan(srgb, vec3(0.04045)));
}

float Luminance(vec3 color)
{
    return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

bool IsBlack(vec3 color)
{
    return dot(color, color) < EPSILON;
}

bool Emits(vec3 emitting)
{
    return dot(emitting, emitting) > EPSILON;
}

vec3 ToneMapping(vec3 linear)
{
    linear = max(vec3(0), linear - vec3(0.004));
    const vec3 srgb = (linear * (6.2 * linear + 0.5)) / (linear * (6.2 * linear + 1.7) + 0.06);
    return srgb;
}

vec3 UnchartedToneMapping(vec3 linear)
{
    const float A = 0.22;
    const float B = 0.30;
    const float C = 0.10;
    const float D = 0.20;
    const float E = 0.01;
    const float F = 0.30;
    const float WP = 11.2;
    linear = ((linear * (A * linear + C * B) + D * E) / (linear * (A * linear + B) + D * F)) - E / F;
    linear /= ((WP * (A * WP + C * B) + D * E) / (WP * (A * WP + B) + D * F)) - E / F;
    return linear;
}

float Select(float a, float b, float s)
{
    return s == 0.0 ? a : b;
}

vec3 Select(vec3 a, vec3 b, float s)
{
    return s == 0.0 ? a : b;
}

float MaxComponent(vec3 v)
{
    return max(v.x, max(v.y, v.z));
}

float Saturate(float x)
{
    return clamp(x, 0.0, 1.0);
}

float Pow2(float x)
{
    return x * x;
}

float Pow5(float x)
{
    return x * x * x * x * x;
}

float Rcp(float x)
{
    return x == 0.0 ? 1e10 : 1.0 / x;
}

vec3 FaceForward(vec3 N, vec3 V)
{
    return faceforward(N, -V, N);
}

vec3 ComputeIrradiance(vec3 coeffs[SH_COEFFICIENT_COUNT], vec3 N)
{
    const float c1 = 0.429043;
    const float c2 = 0.511664;
    const float c3 = 0.743125;
    const float c4 = 0.886227;
    const float c5 = 0.247708;

    const vec3 irradiance = c1 * coeffs[8].xyz * (Pow2(N.x) - Pow2(N.y)) 
        + c3 * coeffs[6].xyz * Pow2(N.z) + c4 * coeffs[0].xyz - c5 * coeffs[6].xyz
        + 2.0 * c1 * (coeffs[4].xyz * N.x * N.y + coeffs[7].xyz * N.x * N.z + coeffs[5].xyz * N.y * N.z)
        + 2.0 * c2 * (coeffs[3].xyz * N.x + coeffs[1].xyz * N.y + coeffs[2].xyz * N.z);

    return irradiance;
}

bool FindClosestIntersectionWithCircle(vec2 o, vec2 d, float R, out float t)
{
    const float A = dot(d, d);
    const float B = 2.0 * dot(o, d);
    const float C = dot(o, o) - R * R;
    
    const float delta = B * B - 4.0 * A * C;

    if (delta < 0.0)
    {
        return false;
    }

    t = (-B + (C <= 0.0 ? sqrt(delta) : -sqrt(delta))) / (2.0 * A);

    return (C <= 0.0) || (B <= 0.0);
}

bool FindClosestIntersectionWithSphere(vec3 o, vec3 d, float R, out float t)
{
    const float A = dot(d, d);
    const float B = 2.0 * dot(o, d);
    const float C = dot(o, o) - R * R;

    const float delta = B * B - 4.0 * A * C;

    if (delta < 0.0)
    {
        return false;
    }

    t = (-B + (C <= 0 ? sqrt(delta) : -sqrt(delta))) / (2 * A);

    return (C <= 0.0) || (B <= 0.0);
}

bool HasIntersectionWithSphere(vec3 o, vec3 d, float R)
{
    float A = dot(d, d);
    float B = 2.0 * dot(o, d);
    float C = dot(o, o) - R * R;

    float delta = B * B - 4.0 * A * C;

    return (delta >= 0.0) && ((C <= 0.0) || (B <= 0.0));
}

#endif
