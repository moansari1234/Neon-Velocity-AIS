#version 300 es
precision highp float;

layout(std140) uniform SceneUniforms {
    mat4 uViewProj;
    vec4 uTrackParams;
    vec4 uTimeParams;
    vec4 uPrimaryColor;
    vec4 uSecondaryColor;
    vec4 uCameraPos;
    vec4 uEffectParams;    // x: uOverdriveFactor, y: uHitFlashFactor, z: uInvulnAlpha, w: uSmoothEnergy
};

uniform vec4 uBodyColor;
uniform vec4 uTrimColor;

in vec3 vLocalPos;
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;
in float vEmissiveMask;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 emissiveColor;

vec3 safeNormalize(vec3 v) {
    float l = length(v);
    return (l > 1e-5) ? (v / l) : vec3(0.0, 1.0, 0.0);
}

// Analytical synthwave HDR environment probe for mirror reflections on metallic paint, glass & chrome
vec3 sampleSynthEnv(vec3 R, float roughness, float overdrive) {
    vec3 skyTop = vec3(0.04, 0.03, 0.14);
    vec3 skyMid = vec3(0.28, 0.08, 0.42);
    vec3 horizonCol = mix(uPrimaryColor.rgb * 1.15, vec3(1.0, 0.56, 0.32), 0.48);
    vec3 roadCol = vec3(0.03, 0.02, 0.07) + uSecondaryColor.rgb * 0.22;

    float up = clamp(R.y, -1.0, 1.0);
    vec3 env;
    if (up >= 0.0) {
        env = mix(horizonCol, skyMid, smoothstep(0.0, 0.28, up));
        env = mix(env, skyTop, smoothstep(0.24, 0.85, up));
        // Subtle overhead cyber-grid lines reflected in roof & glass
        float skyGrid = smoothstep(0.92, 0.99, abs(sin(R.x * 16.0))) +
                        smoothstep(0.92, 0.99, abs(sin(R.z * 16.0)));
        env += mix(uSecondaryColor.rgb, uPrimaryColor.rgb, 0.5) * skyGrid * (0.14 * (1.0 - roughness));
    } else {
        float down = -up;
        env = mix(horizonCol * 0.75, roadCol, smoothstep(0.0, 0.25, down));
        // Wet-road neon lane & guardrail stripe reflection along lower side panels
        float roadStreak = smoothstep(0.84, 0.98, abs(sin(R.x * 10.0)));
        env += uSecondaryColor.rgb * roadStreak * 0.45 * (1.0 - roughness);
    }

    // Horizon sunset disc highlight (-Z)
    vec3 sunDir = safeNormalize(vec3(uTrackParams.y * 0.22, 0.17, -0.98));
    float sunAlign = max(dot(R, sunDir), 0.0);
    float discTight = mix(96.0, 12.0, roughness);
    float discHalo = mix(14.0, 4.0, roughness);
    vec3 sunCol = mix(vec3(1.0, 0.52, 0.28), vec3(1.0, 0.88, 0.42), pow(sunAlign, 8.0));
    env += sunCol * (pow(sunAlign, discTight) * 1.85 + pow(sunAlign, discHalo) * 0.52);

    // Subtle warm tail / cyan edge bounce
    if (overdrive > 0.01) {
        env += vec3(1.0, 0.86, 0.30) * pow(max(R.y, 0.0), 2.0) * 0.35 * overdrive;
    }
    return env;
}

void main() {
    vec3 N = safeNormalize(vNormal);
    vec3 V = safeNormalize(uCameraPos.xyz - vWorldPos);
    vec3 R = reflect(-V, N);
    float ndv = max(dot(N, V), 0.0);
    float fresnel = pow(max(1.0 - ndv, 0.0001), 3.4);
    float overdrive = clamp(uEffectParams.x, 0.0, 1.0);

    vec3 Lsun = safeNormalize(vec3(0.12, 0.36, -0.92));
    vec3 Ltop = safeNormalize(vec3(-0.18, 0.94, 0.28));
    float ndlSun = max(dot(N, Lsun), 0.0);
    float ndlTop = max(dot(N, Ltop), 0.0);

    vec3 lit = vec3(0.0);
    vec3 glowOut = vec3(0.0);

    if (vEmissiveMask > 0.5) {
        // 1. Hot-core HDR Neon Emissive (tail-light bars, headlight slits, trim, hover rings)
        float pulse = 1.25 + 0.25 * uTimeParams.w + 0.55 * overdrive;
        vec3 baseNeon = mix(uTrimColor.rgb, vec3(1.0, 0.92, 0.45), overdrive * 0.42);
        vec3 hotCore = mix(baseNeon, vec3(1.0, 0.96, 1.0), 0.28 * pow(ndv, 1.2));
        vec3 emissive = hotCore * vEmissiveMask * pulse;
        lit = emissive;
        glowOut = baseNeon * vEmissiveMask * pulse;
    } else if (vEmissiveMask < -1.25) {
        // 2. Brushed Mirror Chrome / Alloy Wheel Dish & Quad Exhaust Tips
        // Detect Vector-84 wheel dish UVs (uv.y in [0.16..0.74] encoded by appendSupercarWheelX)
        bool isWheelSpokeZone = (abs(N.x) > 0.55) && (vUv.y > 0.14 && vUv.y < 0.76);
        vec3 env = sampleSynthEnv(R, 0.14, overdrive);

        if (isWheelSpokeZone) {
            // Outer glowing cyan rim ring right where alloy meets rubber tire
            float rimLip = smoothstep(0.66, 0.71, vUv.y) * (1.0 - smoothstep(0.72, 0.75, vUv.y));
            // 5-spoke sculpted alloy pattern
            float spokeWave = abs(sin(vUv.x * 3.14159265 * 5.0));
            float spokeMask = smoothstep(0.38, 0.56, spokeWave);
            float centerCap = 1.0 - smoothstep(0.20, 0.26, vUv.y);
            float alloyMask = max(spokeMask, centerCap);

            vec3 darkCavity = vec3(0.025, 0.028, 0.045) + env * 0.12;
            vec3 chromeCol = mix(vec3(0.32, 0.34, 0.40), env * 1.15, 0.72 + 0.25 * fresnel);
            lit = mix(darkCavity, chromeCol, alloyMask);

            vec3 rimGlow = mix(uTrimColor.rgb, vec3(0.75, 0.98, 1.0), 0.30) *
                           (1.45 + 0.35 * uTimeParams.w + 0.5 * overdrive);
            lit = mix(lit, rimGlow, rimLip);
            glowOut = rimGlow * rimLip;
        } else {
            // Quad exhaust tips, chrome blower, or chrome wheel barrel
            float f0 = 0.78 + 0.22 * fresnel;
            vec3 halfVec = safeNormalize(Ltop + V);
            float spec = pow(max(dot(N, halfVec), 0.0), 96.0);
            lit = vec3(0.18, 0.19, 0.24) * (0.35 + 0.65 * ndlTop) + env * f0 + vec3(1.0) * spec * 0.85;
            // Inner exhaust bore darkening using local Z on rear exhaust caps
            if (N.z > 0.85 && vLocalPos.z > 2.15) {
                lit *= 0.28;
            }
        }
    } else if (vEmissiveMask < -0.75) {
        // 3. Matte Carbon / Rubber Tires / Louver Deck / Rear Diffuser
        vec3 baseMatte = vec3(0.028, 0.030, 0.044);
        vec3 envSoft = sampleSynthEnv(R, 0.72, overdrive);
        vec3 halfTop = safeNormalize(Ltop + V);
        float softSpec = pow(max(dot(N, halfTop), 0.0), 18.0);
        lit = baseMatte * (0.45 + 0.65 * ndlTop + 0.30 * ndlSun)
            + envSoft * (0.04 + 0.18 * fresnel)
            + vec3(0.55, 0.52, 0.70) * softSpec * 0.18;
        // Subtle cyan road bounce on tires & diffuser underside
        lit += uSecondaryColor.rgb * max(-N.y, 0.0) * 0.18;
    } else if (vEmissiveMask < -0.25) {
        // 4. Glossy Mirror-Tinted Glass (Windshield, Side Windows, Canopy)
        vec3 glassBase = vec3(0.012, 0.015, 0.032);
        vec3 envGlass = sampleSynthEnv(R, 0.08, overdrive);
        float glassFres = 0.26 + 0.74 * pow(max(1.0 - ndv, 0.0001), 2.4);
        vec3 halfSun = safeNormalize(Lsun + V);
        vec3 halfTop = safeNormalize(Ltop + V);
        float glints = pow(max(dot(N, halfSun), 0.0), 120.0) * 1.4
                     + pow(max(dot(N, halfTop), 0.0), 80.0) * 0.75;
        lit = glassBase + envGlass * glassFres + vec3(1.0, 0.90, 0.96) * glints;
    } else {
        // 5. Clearcoat Metallic Automotive Paint (uBodyColor)
        vec3 paintAlbedo = uBodyColor.rgb;
        vec3 envPaint = sampleSynthEnv(R, 0.22, overdrive);
        vec3 envClearcoat = sampleSynthEnv(R, 0.06, overdrive);

        vec3 halfSun = safeNormalize(Lsun + V);
        vec3 halfTop = safeNormalize(Ltop + V);
        float specSun = pow(max(dot(N, halfSun), 0.0), 64.0);
        float specTop = pow(max(dot(N, halfTop), 0.0), 48.0);
        float clearcoatSpec = pow(max(dot(N, halfTop), 0.0), 128.0);

        float metallicReflect = 0.34 + 0.56 * fresnel;
        vec3 diffuseTint = mix(vec3(0.16, 0.12, 0.28), vec3(0.95, 0.52, 0.68), ndlSun * 0.55);
        lit = paintAlbedo * (0.28 + 0.52 * ndlTop + diffuseTint * 0.58)
            + paintAlbedo * envPaint * metallicReflect * 1.25
            + envClearcoat * (0.14 + 0.62 * fresnel)
            + vec3(1.0, 0.84, 0.72) * specSun * 0.58
            + vec3(0.90, 0.86, 1.00) * (specTop * 0.35 + clearcoatSpec * 0.75);

        // Strong neon rim/underglow bounce on lower side skirts & downward faces
        float groundBounce = max(-N.y, 0.0);
        float sideBounce = max(0.0, 1.0 - abs(N.y)) * (0.25 + 0.75 * fresnel);
        lit += uSecondaryColor.rgb * (groundBounce * 0.38 + sideBounce * 0.18) * (1.0 + 0.45 * overdrive);
        lit += uPrimaryColor.rgb * max(N.z, 0.0) * fresnel * 0.24;
    }

    fragColor = vec4(lit, 1.0);
    emissiveColor = vec4(glowOut, 1.0);
}
