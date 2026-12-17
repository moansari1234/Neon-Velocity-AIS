#version 300 es
precision highp float;

in vec2 vQuadUv;
in vec4 vColor;
in float vIsStreak;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec4 emissiveColor;

void main() {
    vec3 rgb;
    if (vIsStreak > 0.5) {
        float xDist = abs(vQuadUv.x);
        float yDist = abs(vQuadUv.y);
        if (xDist > 1.0 || yDist > 1.0) {
            discard;
        }
        float coreBeam = exp(-xDist * xDist * 7.5) * (1.0 - yDist * yDist);
        float hotCenter = exp(-xDist * xDist * 18.0) * exp(-yDist * yDist * 2.4) * 0.85;
        rgb = (vColor.rgb * coreBeam * 0.72 + mix(vColor.rgb, vec3(1.0), 0.72) * hotCenter) * vColor.a;
    } else {
        float r2 = dot(vQuadUv, vQuadUv);
        if (r2 > 1.0) {
            discard;
        }
        float falloff = exp(-r2 * 4.2) * (1.0 - r2);
        float hotCore = exp(-r2 * 13.0) * 0.75;
        rgb = (vColor.rgb * falloff + mix(vColor.rgb, vec3(1.0), 0.65) * hotCore) * vColor.a;
    }

    fragColor = vec4(rgb, 1.0);
    emissiveColor = vec4(rgb * 1.15, 1.0);
}
