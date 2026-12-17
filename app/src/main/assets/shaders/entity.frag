#version 300 es
precision highp float;

layout(std140) uniform SceneUniforms {
    mat4 uViewProj;
    vec4 uTrackParams;
    vec4 uTimeParams;      // x: uTrackPhase, y: uScrollZ, z: uTime, w: uBassPulse
    vec4 uPrimaryColor;
    vec4 uSecondaryColor;
    vec4 uCameraPos;
    vec4 uEffectParams;
};

in vec3 vLocalPos;
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;
in float vLocalZ;
in float vEmissiveMask;
in vec4 vInstColor;
in float vIsObstacle;
in float vPulse;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 emissiveColor;

void main() {
    // Compute screen-space barycentric derivatives in uniform control flow
    vec3 bary = vec3(vUv.x, vUv.y, 1.0 - vUv.x - vUv.y);
    vec3 dBary = max(fwidth(bary), vec3(0.0005));
    vec3 edgeSmooth = smoothstep(vec3(0.0), dBary * 2.6, bary);
    float edgeDist = min(min(bary.x, bary.y), bary.z);
    float edgeFactor = 1.0 - min(min(edgeSmooth.x, edgeSmooth.y), edgeSmooth.z);

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPos.xyz - vWorldPos);
    float ndv = max(dot(N, V), 0.0);
    float fresnel = pow(max(1.0 - ndv, 0.0001), 2.2);

    float dist = max(0.0, -vLocalZ);
    float fog = smoothstep(142.0, 218.0, dist);
    vec3 fogColor = mix(vec3(0.18, 0.03, 0.28), uPrimaryColor.rgb * 0.40, 0.50);

    vec3 lit = vec3(0.0);
    vec3 glowOut = vec3(0.0);

    if (vIsObstacle < 0.5) {
        // Collectible Beat Orb: faceted crystal octahedron with white-hot diamond edges & core
        float intensity = max(1.0, vInstColor.a) * (1.05 + 0.30 * vPulse + 0.22 * uTimeParams.w);
        vec3 Lspec = normalize(vec3(0.25, 0.85, -0.45));
        float facetGlint = pow(max(dot(N, normalize(Lspec + V)), 0.0), 28.0);
        float centerGlow = exp(-max(0.0, length(vLocalPos.xz) - 0.05) * 3.8);

        float edgeLine = max(edgeFactor, exp(-edgeDist * 18.0) * 0.85);
        vec3 crystalFill = vInstColor.rgb * (0.55 + 0.75 * fresnel + 0.65 * centerGlow)
                         + vec3(1.0) * facetGlint * 0.65;
        vec3 whiteHotEdge = mix(vInstColor.rgb * 1.45, vec3(1.95, 2.05, 2.15), 0.72);

        lit = mix(crystalFill, whiteHotEdge, edgeLine) * intensity;
        glowOut = mix(vInstColor.rgb * (0.85 + 0.55 * fresnel), whiteHotEdge, edgeLine) * intensity;
    } else {
        // Fiery Triangular Energy Prism Obstacle: molten orange/gold wireframe border + crackling plasma interior
        float pulse = 1.35 + 0.45 * uTimeParams.w;
        float arcA = sin(vLocalPos.x * 18.0 + vLocalPos.y * 14.0 + uTimeParams.z * 11.0);
        float arcB = cos(vLocalPos.x * 13.0 - vLocalPos.y * 21.0 - uTimeParams.z * 8.5);
        float crackle = smoothstep(0.72, 0.99, abs(arcA * arcB));

        float border = max(edgeFactor, exp(-edgeDist * 15.0));
        vec3 darkEmber = vec3(0.28, 0.03, 0.02);
        vec3 plasmaFill = mix(darkEmber, vec3(1.0, 0.24, 0.04), 0.42 + 0.45 * fresnel);
        plasmaFill += vec3(1.0, 0.78, 0.25) * crackle * 1.25;

        vec3 moltenBorder = vec3(1.95, 0.85, 0.22) * (1.20 + 0.25 * sin(uTimeParams.z * 14.0));
        lit = mix(plasmaFill, moltenBorder, border) * pulse;
        glowOut = mix(vec3(1.0, 0.22, 0.04) * (0.55 + crackle), moltenBorder, border) * pulse;
    }

    lit = mix(lit, fogColor, fog);
    glowOut *= (1.0 - fog);

    fragColor = vec4(lit, 1.0);
    emissiveColor = vec4(glowOut, 1.0);
}
