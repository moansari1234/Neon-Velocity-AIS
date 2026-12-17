#version 300 es
precision highp float;

layout(std140) uniform SceneUniforms {
    mat4 uViewProj;
    vec4 uTrackParams;     // x: uCarZ, y: uTrackCurveX, z: uTrackCurveY, w: uTrackWaveAmp
    vec4 uTimeParams;      // x: uTrackPhase, y: uScrollZ, z: uTime, w: uBassPulse
    vec4 uPrimaryColor;
    vec4 uSecondaryColor;
    vec4 uCameraPos;       // xyz: pos, w: aspectRatio
    vec4 uEffectParams;    // x: uOverdriveFactor, y: uHitFlashFactor, z: uInvulnAlpha, w: uSmoothEnergy
};

layout(std140) uniform SpectrumUniforms {
    vec4 uFftBands[8];
    vec4 uAudioStats;      // x: subBass, y: bass, z: mid, w: high
    vec4 uMapState;        // x: mapId (0..4), y: bpm, z: beatPhase, w: corridorSpanZ
};

in vec2 vNdc;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 emissiveColor;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

void main() {
    float aspect = max(0.5, uCameraPos.w);
    vec2 uv = vec2(vNdc.x * aspect, vNdc.y);
    int mapId = int(floor(uMapState.x + 0.5));

    float horizonY = -0.05 + uTrackParams.z * 0.08;
    float skyH = clamp((vNdc.y - horizonY) * 0.95, 0.0, 1.0);

    vec3 skyTop = vec3(0.012, 0.016, 0.048);
    vec3 skyMid = vec3(0.068, 0.024, 0.165);
    vec3 skyHorizon = mix(vec3(0.26, 0.04, 0.34), uPrimaryColor.rgb * 0.42, 0.50);

    if (mapId == 1) {
        skyTop = vec3(0.008, 0.012, 0.036);
        skyMid = vec3(0.024, 0.030, 0.095);
        skyHorizon = mix(vec3(0.05, 0.04, 0.14), mix(uPrimaryColor.rgb, uSecondaryColor.rgb, 0.55) * 0.25, 0.55);
    } else if (mapId == 2) {
        skyTop = vec3(0.018, 0.016, 0.075);
        skyMid = mix(vec3(0.12, 0.035, 0.24), uSecondaryColor.rgb * 0.18, 0.38);
        skyHorizon = mix(uPrimaryColor.rgb * 0.40, uSecondaryColor.rgb * 0.36, 0.45);
    } else if (mapId == 3) {
        skyTop = vec3(0.005, 0.006, 0.020);
        skyMid = vec3(0.014, 0.012, 0.048);
        skyHorizon = mix(vec3(0.04, 0.02, 0.10), uPrimaryColor.rgb * 0.18, 0.45);
    } else if (mapId == 4) {
        float nebWave = 0.5 + 0.5 * sin(uv.x * 2.4 + uv.y * 3.1 + uTimeParams.z * 0.08);
        skyTop = vec3(0.004, 0.005, 0.018);
        skyMid = mix(vec3(0.014, 0.016, 0.055), uSecondaryColor.rgb * 0.10, nebWave * 0.45);
        skyHorizon = mix(vec3(0.016, 0.012, 0.050), uPrimaryColor.rgb * 0.12, 0.35 + 0.25 * nebWave);
    }

    vec3 col = mix(skyHorizon, skyMid, smoothstep(0.0, 0.36, skyH));
    col = mix(col, skyTop, smoothstep(0.28, 0.92, skyH));

    // Subtle cosmic Milky Way nebula mist in upper corners
    if (mapId == 0 || mapId == 2 || mapId == 4) {
        float diag = uv.x * 0.55 - uv.y * 0.95;
        float band = exp(-diag * diag * 3.2) * smoothstep(0.10, 0.65, skyH);
        float cloud = valueNoise(uv * 3.6 + vec2(0.0, uTimeParams.z * 0.01)) * 0.65
                    + valueNoise(uv * 7.8) * 0.35;
        vec3 nebCol = mix(vec3(0.10, 0.14, 0.38), uPrimaryColor.rgb * 0.35, 0.42);
        col += nebCol * band * cloud * 0.48;
    }

    // Below horizon void / reflection
    if (vNdc.y < horizonY) {
        float below = clamp((horizonY - vNdc.y) * 3.0, 0.0, 1.0);
        vec3 abyssCol = (mapId == 4) ? vec3(0.004, 0.006, 0.020) : vec3(0.012, 0.008, 0.032);
        col = mix(skyHorizon * 0.60, abyssCol, below);
    }

    // Faint overhead twilight cyber perspective grid in upper sky (subtle atmosphere)
    if (mapId != 3 && vNdc.y > horizonY + 0.06) {
        float skyDepth = 1.0 / max(0.08, vNdc.y - horizonY + 0.04);
        vec2 gCoord = vec2(uv.x * skyDepth * 0.70, skyDepth * 0.85 + uTimeParams.y * 0.015);
        vec2 gf = abs(fract(gCoord - 0.5) - 0.5);
        float gLine = 1.0 - smoothstep(0.015, 0.048, min(gf.x, gf.y));
        float gFade = smoothstep(0.12, 0.60, skyH) * (1.0 - smoothstep(0.65, 1.0, skyH));
        col += mix(uSecondaryColor.rgb, vec3(0.28, 0.38, 0.85), 0.65) * gLine * gFade * 0.11;
    }

    // Multi-scale crisp twinkling stars
    float starMask = (mapId == 4) ? 1.0 : smoothstep(horizonY + 0.06, horizonY + 0.36, vNdc.y);
    if (starMask > 0.001) {
        float densityA = (mapId == 4) ? 74.0 : 58.0;
        vec2 scA = (uv + vec2(uTrackParams.y * 0.03, uTrackParams.z * 0.015)) * densityA;
        float rndA = hash21(floor(scA));
        if (rndA > 0.968) {
            float d = length(fract(scA) - 0.5);
            float twinkle = 0.65 + 0.35 * sin(uTimeParams.z * 2.2 + rndA * 60.0);
            float star = smoothstep(0.20, 0.015, d) * twinkle * starMask;
            vec3 starTint = mix(vec3(0.86, 0.93, 1.0), uSecondaryColor.rgb, fract(rndA * 21.7) * 0.35);
            col += starTint * star * 1.15;
        }
        vec2 scB = (uv + vec2(uTrackParams.y * 0.015, 0.0)) * 112.0;
        float rndB = hash21(floor(scB) + 17.3);
        if (rndB > 0.974) {
            float dB = length(fract(scB) - 0.5);
            float starB = smoothstep(0.18, 0.02, dB) * starMask * 0.55;
            col += vec3(0.75, 0.82, 1.0) * starB;
        }
    }

    vec3 glowOut = vec3(0.0);

    // Huge Warm Gold-to-Orange-to-Magenta Segmented Retro Sun (Outrun Sunset & Vaporwave Ocean)
    if (mapId == 0 || mapId == 2) {
        vec2 sunCenter = vec2(uTrackParams.y * 0.28, horizonY + 0.29);
        float subPulse = max(uTimeParams.w, uAudioStats.x);
        float sunRadius = 0.33 + subPulse * 0.018;
        float dist = length(uv - sunCenter);

        if (dist < sunRadius * 1.75 && vNdc.y > horizonY - 0.03) {
            float sunMask = 1.0 - smoothstep(sunRadius - 0.005, sunRadius + 0.005, dist);
            float tSun = clamp((uv.y - (sunCenter.y - sunRadius)) / (2.0 * sunRadius), 0.0, 1.0);

            vec3 sunBot = mix(uPrimaryColor.rgb, vec3(1.0, 0.14, 0.48), 0.45);
            vec3 sunMid = vec3(1.0, 0.46, 0.20);
            vec3 sunTop = (mapId == 2) ? mix(vec3(1.0, 0.86, 0.36), uSecondaryColor.rgb, 0.22)
                                       : vec3(1.0, 0.87, 0.30);

            vec3 sunCol = mix(sunBot, sunMid, smoothstep(0.05, 0.52, tSun));
            sunCol = mix(sunCol, sunTop, smoothstep(0.48, 0.92, tSun));

            // Crisp scanline bands across lower 58% of sun disc
            float bandMask = 1.0;
            if (tSun < 0.58) {
                float stripes = fract(tSun * 12.0);
                float cutWidth = mix(0.46, 0.06, tSun / 0.58);
                bandMask = smoothstep(cutWidth - 0.03, cutWidth + 0.03, stripes);
            }

            // Lush smooth sunset atmospheric halo
            float haloInner = exp(-max(0.0, dist - sunRadius * 0.92) * 6.5) * 0.62;
            float haloOuter = exp(-max(0.0, dist - sunRadius * 0.70) * 2.4) * 0.22;
            vec3 haloCol = mix(vec3(1.0, 0.32, 0.42), vec3(1.0, 0.64, 0.28), tSun);
            col += haloCol * (haloInner + haloOuter);
            glowOut += haloCol * haloInner * 0.55;

            float discGain = sunMask * bandMask;
            col = mix(col, sunCol * 1.30, discGain);
            glowOut += sunCol * discGain * (1.05 + 0.22 * subPulse);
        }
    }

    // Subtle atmospheric horizon glow band
    float horizonStrength = (mapId == 3 || mapId == 4) ? 0.16 : 0.46;
    float hLine = exp(-abs(vNdc.y - horizonY) * 22.0);
    vec3 horizonGlow = mix(uPrimaryColor.rgb, uSecondaryColor.rgb, 0.28 + 0.22 * uEffectParams.x);
    col += horizonGlow * hLine * horizonStrength;
    glowOut += horizonGlow * hLine * horizonStrength * 0.85;

    fragColor = vec4(col, 1.0);
    emissiveColor = vec4(glowOut, 1.0);
}
