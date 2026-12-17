#version 300 es
precision highp float;

layout(location = 0) in vec2 aQuadPos;
layout(location = 1) in vec4 aInstPosSize; // xyz: world pos, w: +size (spark/burst) or -size (longitudinal streak)
layout(location = 2) in vec4 aInstColor;   // rgb: HDR neon color, a: alpha

layout(std140) uniform SceneUniforms {
    mat4 uViewProj;
    vec4 uTrackParams;     // x: uCarZ, y: uTrackCurveX, z: uTrackCurveY, w: uTrackWaveAmp
    vec4 uTimeParams;
    vec4 uPrimaryColor;
    vec4 uSecondaryColor;
    vec4 uCameraPos;
    vec4 uEffectParams;
};

uniform vec3 uBillboardRight;
uniform vec3 uBillboardUp;

out vec2 vQuadUv;
out vec4 vColor;
out float vIsStreak;

vec3 applyTrackCurve(vec3 worldPos) {
    float dz = max(0.0, -(worldPos.z - uTrackParams.x));
    float dzNorm = dz * 0.01;
    worldPos.x += uTrackParams.y * dzNorm * dzNorm * 8.0;
    worldPos.y += uTrackParams.z * dzNorm * dzNorm * 4.5
                + sin(dz * 0.035 + uTimeParams.x) * uTrackParams.w;
    return worldPos;
}

void main() {
    vec3 center = applyTrackCurve(aInstPosSize.xyz);
    float rawSize = aInstPosSize.w;
    float absSize = abs(rawSize);
    vec3 offset;
    if (rawSize < 0.0) {
        // Longitudinal wheel/exhaust light streak trailing along +Z road flow
        offset = uBillboardRight * (aQuadPos.x * absSize * 0.85)
               + vec3(0.0, 0.06, 1.0) * (aQuadPos.y * absSize * 4.8);
        vIsStreak = 1.0;
    } else {
        offset = (uBillboardRight * aQuadPos.x + uBillboardUp * aQuadPos.y) * absSize;
        vIsStreak = 0.0;
    }
    vec3 worldPos = center + offset;

    vQuadUv = aQuadPos * 2.0;  // [-1, +1] radial space
    vColor = aInstColor;
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
