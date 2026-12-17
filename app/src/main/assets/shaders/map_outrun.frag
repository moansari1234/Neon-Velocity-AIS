#version 300 es
precision highp float;

layout(std140) uniform SceneUniforms {
    mat4 uViewProj;
    vec4 uTrackParams;
    vec4 uTimeParams;      // x: uTrackPhase, y: uScrollZ, z: uTime, w: uBassPulse
    vec4 uPrimaryColor;
    vec4 uSecondaryColor;
    vec4 uCameraPos;
    vec4 uEffectParams;    // x: overdrive, y: hitFlash, z: invulnAlpha, w: smoothEnergy
};

layout(std140) uniform SpectrumUniforms {
    vec4 uFftBands[8];
    vec4 uAudioStats;      // x: subBass, y: bass, z: mid, w: high
    vec4 uMapState;        // x: mapId, y: bpm, z: beatPhase, w: corridorSpanZ
};

in vec3 vLocalPos;
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;
in float vEmissiveMask;
in float vDrawMode;
in float vFftLevel;
in vec4 vInstColor;
in float vLocalZ;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 emissiveColor;

float aaGridLine(float coord, float halfWidth) {
    float f = abs(fract(coord - 0.5) - 0.5);
    float fw = max(fwidth(coord), 0.0006);
    float line = 1.0 - smoothstep(halfWidth - fw, halfWidth + fw, f);
    return line * clamp(1.0 - fw * 0.85, 0.0, 1.0);
}

vec3 safeNormalize(vec3 v) {
    float l = length(v);
    return (l > 1e-5) ? (v / l) : vec3(0.0, 1.0, 0.0);
}

void main() {
    // Compute derivatives in uniform control flow
    float wireX = aaGridLine(vUv.x, 0.036);
    float wireY = aaGridLine(vUv.y, 0.036);
    float wireDiag = aaGridLine(vUv.x - vUv.y, 0.025);
    float ledCoord = vUv.y * 16.0;
    float ledFw = max(fwidth(ledCoord), 0.002);
    float trunkRing = aaGridLine(vUv.y, 0.07);
    float trunkRib = aaGridLine(vUv.x * 6.0, 0.075);
    float frondLeaf = aaGridLine((vUv.x * 9.0) - abs(vUv.y - 0.5) * 4.5, 0.085);
    float frondEdge = smoothstep(0.36, 0.48, abs(vUv.y - 0.5));
    float frondSpine = 1.0 - smoothstep(0.025, 0.08, abs(vUv.y - 0.5));

    vec3 N = safeNormalize(vNormal);
    vec3 V = safeNormalize(uCameraPos.xyz - vWorldPos);
    float fresnel = pow(max(1.0 - max(dot(N, V), 0.0), 0.0001), 2.5);
    float overdrive = clamp(uEffectParams.x, 0.0, 1.0);

    vec3 primary = uPrimaryColor.rgb * vInstColor.rgb;
    vec3 secondary = uSecondaryColor.rgb * vInstColor.rgb;
    vec3 violetWire = mix(primary, vec3(0.72, 0.22, 1.0), 0.55);
    float emissiveScale = max(0.5, vInstColor.a);

    vec3 lit = vec3(0.0);
    vec3 glowOut = vec3(0.0);
    float dist = max(0.0, -vLocalZ);
    vec3 fogColor = mix(vec3(0.18, 0.03, 0.28), uPrimaryColor.rgb * 0.36, 0.50);

    if (vDrawMode < 0.5) {
        // Backdrop: Distant deep-indigo wireframe mountain horizon arch
        float wire = max(wireX, max(wireY, wireDiag * 0.72));
        float peakGrad = clamp(vLocalPos.y / 34.0, 0.0, 1.0);
        vec3 ridgeCol = mix(violetWire, primary, 0.25 + 0.55 * peakGrad);
        float pulse = 0.92 + 0.40 * uAudioStats.y + 0.25 * uTimeParams.w;
        vec3 darkBody = vec3(0.016, 0.012, 0.044) + violetWire * 0.03 * (1.0 - peakGrad);
        lit = darkBody + ridgeCol * wire * pulse * 1.15;
        glowOut = ridgeCol * wire * pulse * 1.05;
    } else if (vDrawMode < 1.5) {
        // Secondary: Sleek flanking horizon equalizer silhouettes
        float ledCell = abs(fract(ledCoord) - 0.5);
        float ledSeg = 1.0 - smoothstep(0.36 - ledFw, 0.36 + ledFw, ledCell);
        vec3 barGrad = mix(violetWire, primary, clamp(vUv.y * 1.1, 0.0, 1.0));
        float intensity = (0.55 + 0.75 * vFftLevel + 0.28 * uTimeParams.w) * (0.45 + 0.55 * ledSeg);
        lit = barGrad * intensity;
        glowOut = barGrad * intensity * 0.85;
    } else if (vDrawMode < 2.5) {
        // Corridor Prop: Slender wireframe neon palm trees
        if (vEmissiveMask < 0.5) {
            float trunkWire = max(trunkRing * 0.85, trunkRib);
            vec3 trunkGlow = mix(primary, vec3(0.85, 0.24, 1.0), 0.40) *
                             (0.85 + 0.40 * vFftLevel + 0.30 * uTimeParams.w);
            lit = vec3(0.018, 0.012, 0.042) + trunkGlow * (trunkWire + fresnel * 0.35);
            glowOut = trunkGlow * trunkWire * 0.90;
        } else if (vEmissiveMask < 1.2) {
            float ringPulse = (1.10 + 0.50 * vFftLevel + 0.35 * uTimeParams.w) * emissiveScale;
            vec3 ringCol = primary * ringPulse;
            lit = ringCol;
            glowOut = ringCol;
        } else {
            // Feathery wireframe palm fronds with glowing ribs, edge & spine
            float wireframe = max(frondSpine, max(frondEdge * 0.95, frondLeaf * 0.92));
            float tipBlend = clamp(vUv.x, 0.0, 1.0);
            vec3 frondCol = mix(primary, mix(vec3(0.88, 0.28, 1.0), secondary, 0.15), tipBlend * 0.55);
            float pulse = (0.95 + 0.55 * vFftLevel + 0.35 * uTimeParams.w + 0.35 * overdrive) * emissiveScale;
            vec3 darkLeaf = vec3(0.03, 0.01, 0.06);
            lit = mix(darkLeaf, frondCol * pulse * 1.35, 0.22 + 0.78 * wireframe);
            glowOut = frondCol * pulse * (0.25 + 0.95 * wireframe);
        }

        float fog = smoothstep(145.0, 218.0, dist);
        lit = mix(lit, fogColor, fog);
        glowOut *= (1.0 - fog);
    } else {
        // Corridor Aux Prop: Seamless 29-unit wireframe mountain ridges flanking road
        float wire = max(wireX, max(wireY, wireDiag * 0.75));
        float heightGrad = clamp(vLocalPos.y / 14.0, 0.0, 1.0);
        vec3 ridgeCol = mix(violetWire, primary, 0.25 + 0.55 * heightGrad);
        float pulse = (0.95 + 0.45 * vFftLevel + 0.30 * uTimeParams.w + 0.35 * overdrive) * emissiveScale;

        lit = vec3(0.016, 0.012, 0.044) + ridgeCol * wire * pulse * 1.15;
        glowOut = ridgeCol * wire * pulse * 1.05;

        float fog = smoothstep(160.0, 214.0, dist);
        lit = mix(lit, fogColor, fog);
        glowOut *= (1.0 - fog);
    }

    fragColor = vec4(lit, 1.0);
    emissiveColor = vec4(glowOut, 1.0);
}
