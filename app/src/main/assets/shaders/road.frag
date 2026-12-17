#version 300 es
precision highp float;

layout(std140) uniform SceneUniforms {
    mat4 uViewProj;
    vec4 uTrackParams;
    vec4 uTimeParams;      // x: uTrackPhase, y: uScrollZ, z: uTime, w: uBassPulse
    vec4 uPrimaryColor;
    vec4 uSecondaryColor;
    vec4 uCameraPos;
    vec4 uEffectParams;    // x: uOverdriveFactor, y: uHitFlashFactor, z: uInvulnAlpha, w: uSmoothEnergy
};

layout(std140) uniform SpectrumUniforms {
    vec4 uFftBands[8];
    vec4 uAudioStats;      // x: subBass, y: bass, z: mid, w: high
    vec4 uMapState;        // x: mapId (0..4), y: bpm, z: beatPhase, w: corridorSpanZ
};

uniform vec4 uCarReflect;  // x: carX, y: overdrive, z: rollRad, w: speedRatio

in vec3 vLocalPos;
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;
in float vEmissiveMask;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 emissiveColor;

float aaGridLine(float coord, float halfWidth) {
    float f = abs(fract(coord - 0.5) - 0.5);
    float fw = max(fwidth(coord), 0.0006);
    float line = 1.0 - smoothstep(halfWidth - fw, halfWidth + fw, f);
    return line * clamp(1.0 - fw * 0.75, 0.0, 1.0);
}

vec3 hsvPaletteShift(float h) {
    vec3 k = vec3(1.0, 2.0 / 3.0, 1.0 / 3.0);
    vec3 p = abs(fract(vec3(h) + k) * 6.0 - 3.0);
    return clamp(p - 1.0, 0.0, 1.0);
}

void main() {
    float x = vLocalPos.x;
    float absX = abs(x);
    float y = vLocalPos.y;
    float zScrolled = vLocalPos.z - uTimeParams.y;
    float overdrive = clamp(uEffectParams.x, 0.0, 1.0);
    int mapId = int(floor(uMapState.x + 0.5));
    float isOrbitalGlass = (mapId == 4) ? 1.0 : 0.0;
    float hasSun = (mapId == 0 || mapId == 2) ? 1.0 : 0.0;

    // Precompute all screen-space derivatives in uniform control flow
    float gridZ = aaGridLine(zScrolled * 0.16, 0.022);
    float gridX = aaGridLine((x + 4.8) / 1.6, 0.018);
    float divFw = max(fwidth(x), 0.002);
    float postWave = aaGridLine(zScrolled * 0.125, 0.036);

    vec3 prism = hsvPaletteShift(fract(uTimeParams.z * 0.45 - vLocalPos.z * 0.012));
    vec3 primaryNeon = mix(uPrimaryColor.rgb, prism, overdrive * 0.70);
    vec3 secondaryNeon = mix(uSecondaryColor.rgb, hsvPaletteShift(fract(uTimeParams.z * 0.45 + 0.35)), overdrive * 0.65);

    // Subtle wet-asphalt micro-ripple normal perturbation
    float rippleA = sin(zScrolled * 1.9 + x * 2.1);
    float rippleB = cos(zScrolled * 3.3 - x * 2.7);
    vec3 N = normalize(vNormal + vec3(rippleA * 0.012, 0.0, rippleB * 0.016));
    vec3 V = normalize(uCameraPos.xyz - vWorldPos);
    vec3 R = reflect(-V, N);
    float ndv = max(dot(N, V), 0.0);
    float fresnel = pow(max(1.0 - ndv, 0.0001), 2.8);

    vec3 baseCol = vec3(0.0);
    vec3 glowAccum = vec3(0.0);

    bool isRailGeo = (absX > 4.795) || (vEmissiveMask > 0.5);

    if (!isRailGeo) {
        // -----------------------------------------------------------------
        // Wet Glossy Mirror Asphalt (or Translucent Glass Deck on Map 5)
        // -----------------------------------------------------------------
        vec3 deepAsphalt = vec3(0.010, 0.012, 0.024);
        vec3 skyReflect = mix(vec3(0.16, 0.04, 0.28), primaryNeon * 0.45 + vec3(0.08, 0.05, 0.18), 0.55);

        // Shimmering golden-orange-to-magenta sunset reflection pillar ahead
        float sunTargetX = uTrackParams.y * 0.22;
        float sunAlign = exp(-pow((R.x - sunTargetX) * 6.5, 2.0));
        float sunSpread = exp(-abs(x - sunTargetX * 4.0) * 0.36);
        float shimmer = 0.80 + 0.20 * sin(zScrolled * 2.4 + x * 3.6);
        float distFade = smoothstep(0.0, 26.0, -vLocalPos.z);
        vec3 sunRefCol = mix(primaryNeon * 1.15, vec3(1.0, 0.68, 0.26), 0.55 * sunAlign);
        vec3 sunPillar = sunRefCol * (sunAlign * 0.65 + sunSpread * 0.24) * shimmer * distFade * hasSun;

        // Real-time vehicle tail-light + cyan underglow reflection on wet asphalt
        float carX = uCarReflect.x;
        float dxCar = x - carX;
        float dzBehind = vLocalPos.z - 1.25;
        float tailMask = exp(-pow(dxCar * 1.15, 2.0)) *
                         smoothstep(-0.6, 0.9, dzBehind) *
                         exp(-max(0.0, dzBehind) * 0.28);
        float tireMask = (exp(-pow((dxCar - 0.94) * 3.2, 2.0)) +
                          exp(-pow((dxCar + 0.94) * 3.2, 2.0))) *
                         smoothstep(-0.4, 0.7, dzBehind) *
                         exp(-max(0.0, dzBehind) * 0.24);
        vec3 carWetRef = primaryNeon * tailMask * (0.72 + 0.35 * overdrive)
                       + secondaryNeon * tireMask * (0.62 + 0.40 * overdrive);

        // Dual guardrail neon reflection bleeding softly across wet road shoulders
        float edgeDist = max(0.0, 4.80 - absX);
        vec3 railWash = primaryNeon * exp(-edgeDist * 1.85) * 0.48
                      + secondaryNeon * exp(-edgeDist * 3.40) * 0.52;

        vec3 glassTint = vec3(0.016, 0.036, 0.095) + secondaryNeon * fresnel * 0.28;
        baseCol = mix(deepAsphalt + skyReflect * (0.14 + 0.62 * fresnel) + sunPillar + carWetRef + railWash,
                      glassTint,
                      isOrbitalGlass);

        // Crisp etched architectural grid lines (clean dark-blue-violet sheen, zero clutter)
        float subGrid = max(gridZ, gridX * 0.55);
        vec3 gridCol = mix(vec3(0.18, 0.26, 0.52), secondaryNeon, 0.48 + 0.25 * isOrbitalGlass + 0.25 * overdrive);
        baseCol += gridCol * subGrid * (0.28 + 0.16 * isOrbitalGlass + 0.22 * overdrive);
        glowAccum += gridCol * subGrid * (0.16 + 0.25 * overdrive);

        // Razor-sharp glowing electric cyan dashed lane dividers at x = -1.6 and x = +1.6
        float divDist = min(abs(x + 1.6), abs(x - 1.6));
        float dashPattern = smoothstep(0.22, 0.28, abs(fract(zScrolled * 0.075) - 0.5));
        float laneCore = (1.0 - smoothstep(0.042 - divFw, 0.042 + divFw, divDist)) * dashPattern;
        float laneHalo = exp(-divDist * 8.5) * dashPattern;
        vec3 divCol = mix(secondaryNeon, vec3(0.85, 0.99, 1.0), laneCore * 0.45) * (1.45 + 0.45 * overdrive);
        baseCol += divCol * (laneCore + laneHalo * 0.35);
        glowAccum += secondaryNeon * (laneCore * 1.40 + laneHalo * 0.50) * (1.0 + 0.40 * overdrive);

        // Crisp cyan curb strip right along outer road shoulder (x near +/-4.78)
        float curbMask = exp(-pow((absX - 4.77) * 26.0, 2.0));
        vec3 curbCol = secondaryNeon * curbMask * (1.35 + 0.40 * uTimeParams.w + 0.45 * overdrive);
        baseCol += curbCol;
        glowAccum += curbCol * 1.25;
    } else {
        // -----------------------------------------------------------------
        // Metallic Steel W-Beam Guardrail + Dual Neon Tubes (Magenta + Cyan)
        // -----------------------------------------------------------------
        float beamProfile = 0.5 + 0.5 * sin(y * 54.0);
        vec3 steelAlbedo = vec3(0.11, 0.12, 0.17);
        vec3 steelEnv = mix(vec3(0.18, 0.14, 0.30), vec3(0.65, 0.45, 0.85), fresnel);
        vec3 steelLit = steelAlbedo * (0.45 + 0.55 * beamProfile) + steelEnv * (0.28 + 0.65 * fresnel);

        // Vertical support post accents every 8m
        steelLit *= (1.0 - 0.35 * postWave * step(y, 0.18));

        // Upper-inner hot magenta tube + lower-outer cyan curb glow strip
        float innerFace = 1.0 - smoothstep(4.82, 5.06, absX);
        float magentaTube = exp(-pow((y - 0.13) * 24.0, 2.0)) * innerFace;
        float cyanTube = exp(-pow((y - 0.035) * 28.0, 2.0)) * (0.35 + 0.65 * innerFace);
        float topSteelTrim = smoothstep(0.19, 0.24, y) * 0.30;

        float neonBoost = 1.35 + 0.42 * uTimeParams.w + 0.55 * overdrive;
        vec3 magGlow = mix(primaryNeon, vec3(1.0, 0.78, 0.94), 0.22 * magentaTube) * magentaTube * neonBoost * 1.35;
        vec3 cynGlow = mix(secondaryNeon, vec3(0.80, 0.98, 1.0), 0.22 * cyanTube) * cyanTube * neonBoost * 1.25;

        baseCol = steelLit * (1.0 + topSteelTrim) + magGlow + cynGlow;
        glowAccum = magGlow + cynGlow;
    }

    // Distance horizon fog adapted to active map theme
    float dist = max(0.0, -vLocalPos.z);
    float fog = smoothstep(142.0, 218.0, dist);
    vec3 fogColor = mix(vec3(0.16, 0.03, 0.26), uPrimaryColor.rgb * 0.36, 0.50);
    if (mapId == 1) {
        fogColor = mix(vec3(0.025, 0.03, 0.085), uPrimaryColor.rgb * 0.22, 0.35);
    } else if (mapId == 3) {
        fogColor = mix(vec3(0.025, 0.015, 0.085), mix(uPrimaryColor.rgb, uSecondaryColor.rgb, 0.55) * 0.40, 0.60);
    } else if (mapId == 4) {
        fogColor = vec3(0.010, 0.010, 0.038);
    }

    vec3 finalCol = mix(baseCol, fogColor, fog);
    vec3 finalGlow = glowAccum * (1.0 - fog);

    float featureAlpha = clamp(max(max(gridZ * 0.55, exp(-pow((absX - 4.77) * 26.0, 2.0))), 0.0), 0.0, 1.0);
    float railAlpha = isRailGeo ? 1.0 : 0.0;
    float glassAlpha = clamp(max(0.36 + 0.64 * featureAlpha, railAlpha), 0.36, 1.0);
    float roadAlpha = mix(1.0, glassAlpha, isOrbitalGlass);
    float emissiveAlpha = mix(1.0, clamp(max(finalGlow.r, max(finalGlow.g, finalGlow.b)), 0.0, 1.0), isOrbitalGlass);

    fragColor = vec4(finalCol, roadAlpha);
    emissiveColor = vec4(finalGlow, emissiveAlpha);
}
