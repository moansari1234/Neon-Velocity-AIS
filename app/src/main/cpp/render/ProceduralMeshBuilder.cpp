#include "render/ProceduralMeshBuilder.hpp"
#include "render/meshes/MeshPrimitives.hpp"

#include <array>
#include <cmath>

namespace neon {

MeshData ProceduralMeshBuilder::buildRoadRibbon() {
    MeshData road;
    const uint32_t rings = kRoadSegments + 1;
    // Cross-section points per longitudinal ring:
    // 0: left rail outer bottom  (-5.4, 0.0)
    // 1: left rail outer top     (-5.4, 0.24)
    // 2: left rail inner top     (-4.8, 0.24)
    // 3: road left edge          (-4.8, 0.0)
    // 4: road center             ( 0.0, 0.0)
    // 5: road right edge         (+4.8, 0.0)
    // 6: right rail inner top    (+4.8, 0.24)
    // 7: right rail outer top    (+5.4, 0.24)
    // 8: right rail outer bottom (+5.4, 0.0)
    struct ProfileSample {
        float x;
        float y;
        glm::vec3 normal;
        float u;
        float emissive;
    };

    const float outerX = kRoadSurfaceHalfWidth + kRailWidth;  // 5.4
    const float edgeX = kRoadSurfaceHalfWidth;                // 4.8
    constexpr float kRailHeight = 0.24f;

    const std::array<ProfileSample, 9> profile = {{
        {-outerX, 0.0f, {-1.0f, 0.2f, 0.0f}, 0.00f, 0.95f},
        {-outerX, kRailHeight, {-0.5f, 0.85f, 0.0f}, 0.03f, 1.15f},
        {-edgeX, kRailHeight, {0.5f, 0.85f, 0.0f}, 0.06f, 1.15f},
        {-edgeX, 0.0f, {0.0f, 1.0f, 0.0f}, 0.10f, 0.00f},
        {0.0f, 0.0f, {0.0f, 1.0f, 0.0f}, 0.50f, 0.00f},
        {edgeX, 0.0f, {0.0f, 1.0f, 0.0f}, 0.90f, 0.00f},
        {edgeX, kRailHeight, {-0.5f, 0.85f, 0.0f}, 0.94f, 1.15f},
        {outerX, kRailHeight, {0.5f, 0.85f, 0.0f}, 0.97f, 1.15f},
        {outerX, 0.0f, {1.0f, 0.2f, 0.0f}, 1.00f, 0.95f},
    }};

    constexpr uint32_t kCols = static_cast<uint32_t>(profile.size());
    road.vertices.reserve(rings * kCols);
    road.indices.reserve(kRoadSegments * (kCols - 1) * 6);

    for (uint32_t r = 0; r < rings; ++r) {
        const float t = static_cast<float>(r) / static_cast<float>(kRoadSegments);
        const float z = kRoadZStart + (kRoadZEnd - kRoadZStart) * t;
        for (uint32_t c = 0; c < kCols; ++c) {
            road.vertices.push_back(Vertex{
                glm::vec3(profile[c].x, profile[c].y, z),
                mesh_prim::safeNormalize(profile[c].normal),
                glm::vec2(profile[c].u, t * 40.0f),
                profile[c].emissive,
            });
        }
    }

    for (uint32_t r = 0; r < kRoadSegments; ++r) {
        for (uint32_t c = 0; c < kCols - 1; ++c) {
            const uint32_t i0 = r * kCols + c;
            const uint32_t i1 = i0 + 1;
            const uint32_t i2 = (r + 1) * kCols + c;
            const uint32_t i3 = i2 + 1;

            road.indices.push_back(i0);
            road.indices.push_back(i1);
            road.indices.push_back(i3);

            road.indices.push_back(i0);
            road.indices.push_back(i3);
            road.indices.push_back(i2);
        }
    }

    return road;
}

MeshData ProceduralMeshBuilder::buildFullscreenQuad() {
    MeshData quad;
    quad.vertices = {
        Vertex{{-1.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, 0.0f},
        Vertex{{1.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}, 0.0f},
        Vertex{{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}, 0.0f},
        Vertex{{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}, 0.0f},
    };
    quad.indices = {0, 1, 2, 0, 2, 3};
    return quad;
}

MeshData ProceduralMeshBuilder::buildBeatOrb() {
    MeshData orb;
    // 24-triangle faceted crystal octahedron (within 20..40 tri budget):
    // 8-triangle inner hot crystal core (emissiveMask = 2.15f)
    // + 16-triangle outer beveled 8-sided crystal prism (emissiveMask = 1.30f) with barycentric UVs
    const glm::vec3 coreTop(0.0f, 0.48f, 0.0f);
    const glm::vec3 coreBot(0.0f, -0.48f, 0.0f);
    const std::array<glm::vec3, 4> coreRing = {{
        {0.0f, 0.0f, 0.34f},
        {0.34f, 0.0f, 0.0f},
        {0.0f, 0.0f, -0.34f},
        {-0.34f, 0.0f, 0.0f},
    }};
    const glm::vec2 uvA(0.0f, 0.0f);
    const glm::vec2 uvB(1.0f, 0.0f);
    const glm::vec2 uvC(0.0f, 1.0f);
    for (std::size_t i = 0; i < 4; ++i) {
        const glm::vec3& a = coreRing[i];
        const glm::vec3& b = coreRing[(i + 1u) % 4u];
        mesh_prim::appendTriAuto(orb, a, b, coreTop, 2.15f, uvA, uvB, uvC);
        mesh_prim::appendTriAuto(orb, b, a, coreBot, 2.15f, uvA, uvB, uvC);
    }

    constexpr int32_t kSegs = 8;
    constexpr float kOuterR = 0.62f;
    const glm::vec3 outerTop(0.0f, 0.72f, 0.0f);
    const glm::vec3 outerBot(0.0f, -0.72f, 0.0f);
    for (int32_t i = 0; i < kSegs; ++i) {
        const float a0 = (static_cast<float>(i) / static_cast<float>(kSegs)) * mesh_prim::kTwoPi;
        const float a1 = (static_cast<float>(i + 1) / static_cast<float>(kSegs)) * mesh_prim::kTwoPi;
        const glm::vec3 p0(kOuterR * std::cos(a0), 0.0f, kOuterR * std::sin(a0));
        const glm::vec3 p1(kOuterR * std::cos(a1), 0.0f, kOuterR * std::sin(a1));
        mesh_prim::appendTriAuto(orb, p1, p0, outerTop, 1.30f, uvA, uvB, uvC);
        mesh_prim::appendTriAuto(orb, p0, p1, outerBot, 1.30f, uvA, uvB, uvC);
    }
    return orb;
}

MeshData ProceduralMeshBuilder::buildObstacleBarrier() {
    MeshData obs;
    // Blazing 3D triangular fiery energy prism spanning 1 lane: width = 2.6f, height = 1.6f
    // Barycentric face UVs allow entity.frag to render molten wireframe borders + crackling plasma veins.
    const glm::vec3 fl(-1.30f, 0.00f, 0.34f);
    const glm::vec3 fr(1.30f, 0.00f, 0.34f);
    const glm::vec3 rr(1.30f, 0.00f, -0.34f);
    const glm::vec3 rl(-1.30f, 0.00f, -0.34f);
    const glm::vec3 apexF(0.00f, 1.60f, 0.14f);
    const glm::vec3 apexB(0.00f, 1.60f, -0.14f);

    const glm::vec2 uvA(0.0f, 0.0f);
    const glm::vec2 uvB(1.0f, 0.0f);
    const glm::vec2 uvC(0.0f, 1.0f);

    // Front (+Z facing player) and Rear (-Z) equilateral-style delta faces
    mesh_prim::appendTriAuto(obs, fl, fr, apexF, 1.85f, uvA, uvB, uvC);
    mesh_prim::appendTriAuto(obs, rr, rl, apexB, 1.85f, uvA, uvB, uvC);

    // Left & Right beveled energy flanks
    mesh_prim::appendTriAuto(obs, rl, fl, apexF, 1.75f, uvA, uvB, uvC);
    mesh_prim::appendTriAuto(obs, rl, apexF, apexB, 1.75f, uvA, uvB, uvC);
    mesh_prim::appendTriAuto(obs, fr, rr, apexB, 1.75f, uvA, uvB, uvC);
    mesh_prim::appendTriAuto(obs, fr, apexB, apexF, 1.75f, uvA, uvB, uvC);

    // Bottom anchor base
    mesh_prim::appendTriAuto(obs, fl, rl, rr, 1.50f, uvA, uvB, uvC);
    mesh_prim::appendTriAuto(obs, fl, rr, fr, 1.50f, uvA, uvB, uvC);

    // Inner bright plasma core ridge accent
    mesh_prim::appendBox(obs, {-0.84f, 0.04f, -0.12f}, {0.84f, 0.16f, 0.12f}, 2.05f);

    return obs;
}

MapMeshes ProceduralMeshBuilder::buildMapEnvironment(MapId id) {
    switch (id) {
        case MapId::OutrunSunset:
            return buildOutrunSunsetMap();
        case MapId::CyberpunkMetropolis:
            return buildCyberpunkMetropolisMap();
        case MapId::VaporwaveOcean:
            return buildVaporwaveOceanMap();
        case MapId::HyperspaceTunnel:
            return buildHyperspaceTunnelMap();
        case MapId::OrbitalSpaceRing:
            return buildOrbitalSpaceRingMap();
    }
    return buildOutrunSunsetMap();
}

}  // namespace neon
