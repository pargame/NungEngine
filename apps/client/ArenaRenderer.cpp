#include "ArenaRenderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "core/Math3D.hpp"
#include "rhi/SceneGeometry.hpp"
#include "sim/Combat.hpp"

namespace nung {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr std::array<float, 3> kHitstunColor = {1.0f, 0.85f, 0.20f};
constexpr std::array<float, 3> kRunColor     = {0.15f, 0.85f, 1.0f};
constexpr std::array<float, 3> kHurtboxColor = {0.25f, 0.95f, 0.45f};
constexpr std::array<float, 3> kHitboxColor  = {1.0f, 0.15f, 0.15f};

constexpr std::array<std::array<float, 3>, 4> kSlotColors = {{
    {0.20f, 0.55f, 0.95f},
    {0.95f, 0.48f, 0.18f},
    {0.25f, 0.82f, 0.45f},
    {0.85f, 0.30f, 0.85f},
}};

float yawFromDir8(int8_t dir8) noexcept {
    // 0: +Z (0 rad), 1: SE (+pi/4), 2: +X (+pi/2), ..., 7: SW (-pi/4)
    const int idx = (dir8 >= 0 && dir8 < 8) ? static_cast<int>(dir8) : 0;
    return static_cast<float>(idx) * (kPi * 0.25f);
}

float lerpAngleShortest(float a, float b, float t) noexcept {
    float diff = std::fmod(b - a, 2.0f * kPi);
    if (diff >  kPi) diff -= 2.0f * kPi;
    if (diff < -kPi) diff += 2.0f * kPi;
    return a + diff * t;
}

std::unique_ptr<rhi::ITexture> createDepthTexture(rhi::IDevice* device, uint32_t w, uint32_t h) {
    rhi::TextureDesc d{};
    d.width = std::max(1u, w);
    d.height = std::max(1u, h);
    d.format = rhi::TextureFormat::Depth32F;
    d.sampleCount = 1;
    d.renderTarget = true;
    d.shaderRead = false;
    d.memoryless = true;
    d.debugName = "ArenaDepth";
    return device->createTexture(d);
}

rhi::PipelineDesc makeScenePipelineDesc(rhi::TextureFormat colorFormat, bool wireframe) {
    rhi::PipelineDesc d{};
    d.passKind = rhi::ShaderPassKind::Scene;
    d.colorFormat = colorFormat;
    d.depthFormat = rhi::TextureFormat::Depth32F;
    d.hasDepth = true;
    d.sampleCount = 1;
    d.cullMode = wireframe ? rhi::CullMode::None : rhi::CullMode::Back;
    d.fillMode = wireframe ? rhi::FillMode::Wireframe : rhi::FillMode::Solid;
    d.depthTest = true;
    d.depthWrite = !wireframe;
    d.blendEnable = false;
    return d;
}

// Procedural vertical capsule with feet at y = 0 (bottom hemisphere center at y = radius)
void buildVerticalCapsuleGeometry(float radius, float halfSegment, int slices, int hemiRings,
                                  std::vector<Vertex>& verts, std::vector<uint16_t>& indices) {
    verts.clear();
    indices.clear();

    const float bottomY = radius;
    const float topY = radius + halfSegment * 2.0f;

    struct RingSpec { float y; float r; float ny; float nr; };
    std::vector<RingSpec> rings;
    // Top hemisphere: pole (theta = 0) down to equator (theta = pi/2)
    for (int i = 0; i <= hemiRings; ++i) {
        const float theta = (kPi * 0.5f) * static_cast<float>(i) / static_cast<float>(hemiRings);
        const float ct = std::cos(theta);
        const float st = std::sin(theta);
        rings.push_back({topY + radius * ct, radius * st, ct, st});
    }
    // Bottom hemisphere: equator (theta = pi/2) down to south pole (theta = pi)
    for (int i = 0; i <= hemiRings; ++i) {
        const float theta = (kPi * 0.5f) + (kPi * 0.5f) * static_cast<float>(i) / static_cast<float>(hemiRings);
        const float ct = std::cos(theta);
        const float st = std::sin(theta);
        rings.push_back({bottomY + radius * ct, radius * st, ct, st});
    }

    const int cols = slices + 1;
    for (const auto& ring : rings) {
        for (int s = 0; s <= slices; ++s) {
            const float phi = (2.0f * kPi) * static_cast<float>(s) / static_cast<float>(slices);
            const float cp = std::cos(phi);
            const float sp = std::sin(phi);
            verts.push_back({
                {ring.r * sp, ring.y, ring.r * cp},
                {ring.nr * sp, ring.ny, ring.nr * cp},
                {1.0f, 1.0f, 1.0f}
            });
        }
    }

    const int ringCount = static_cast<int>(rings.size());
    for (int r = 0; r < ringCount - 1; ++r) {
        for (int s = 0; s < slices; ++s) {
            const auto i0 = static_cast<uint16_t>(r * cols + s);
            const auto i1 = static_cast<uint16_t>(i0 + 1);
            const auto i2 = static_cast<uint16_t>((r + 1) * cols + s);
            const auto i3 = static_cast<uint16_t>(i2 + 1);
            indices.push_back(i0);
            indices.push_back(i2);
            indices.push_back(i1);
            indices.push_back(i1);
            indices.push_back(i2);
            indices.push_back(i3);
        }
    }
}

void buildUnitSphereGeometry(int slices, int stacks,
                             std::vector<Vertex>& verts, std::vector<uint16_t>& indices) {
    verts.clear();
    indices.clear();
    const int cols = slices + 1;
    for (int r = 0; r <= stacks; ++r) {
        const float theta = kPi * static_cast<float>(r) / static_cast<float>(stacks);
        const float ct = std::cos(theta);
        const float st = std::sin(theta);
        for (int s = 0; s <= slices; ++s) {
            const float phi = (2.0f * kPi) * static_cast<float>(s) / static_cast<float>(slices);
            const float cp = std::cos(phi);
            const float sp = std::sin(phi);
            verts.push_back({
                {st * sp, ct, st * cp},
                {st * sp, ct, st * cp},
                {1.0f, 1.0f, 1.0f}
            });
        }
    }
    for (int r = 0; r < stacks; ++r) {
        for (int s = 0; s < slices; ++s) {
            const auto i0 = static_cast<uint16_t>(r * cols + s);
            const auto i1 = static_cast<uint16_t>(i0 + 1);
            const auto i2 = static_cast<uint16_t>((r + 1) * cols + s);
            const auto i3 = static_cast<uint16_t>(i2 + 1);
            indices.push_back(i0);
            indices.push_back(i2);
            indices.push_back(i1);
            indices.push_back(i1);
            indices.push_back(i2);
            indices.push_back(i3);
        }
    }
}

Vec3 interpolatedFighterPos(const SimState& prevSim, const SimState& currSim,
                            uint32_t slot, float alpha) noexcept {
    const auto& curr = currSim.fighters[slot];
    const auto& prev = prevSim.fighters[slot];
    if (prev.active && prev.id == curr.id) {
        return Vec3::lerp(prev.pos, curr.pos, alpha);
    }
    return curr.pos;
}

float interpolatedFighterYaw(const SimState& prevSim, const SimState& currSim,
                             uint32_t slot, float alpha) noexcept {
    const auto& curr = currSim.fighters[slot];
    const auto& prev = prevSim.fighters[slot];
    const float currYaw = yawFromDir8(curr.facingDir8);
    if (prev.active && prev.id == curr.id) {
        return lerpAngleShortest(yawFromDir8(prev.facingDir8), currYaw, alpha);
    }
    return currYaw;
}

} // namespace

ArenaRenderer::ArenaRenderer(rhi::IDevice* device, const SimConfig& config) : _device(device) {
    const rhi::TextureFormat swapFmt = _device->swapchain()->format();
    _solidPso = _device->createPipeline(makeScenePipelineDesc(swapFmt, false));
    _wirePso = _device->createPipeline(makeScenePipelineDesc(swapFmt, true));

    _cubeMesh.vb = _device->createBuffer(rhi::BufferUsage::Vertex, kCubeVertices.data(),
                                         kCubeVertices.size() * sizeof(Vertex));
    _cubeMesh.ib = _device->createBuffer(rhi::BufferUsage::Index, kCubeIndices.data(),
                                         kCubeIndices.size() * sizeof(uint16_t));
    _cubeMesh.indexCount = static_cast<uint32_t>(kCubeIndices.size());

    rebuildFighterMesh(config.fighter);

    std::vector<Vertex> verts;
    std::vector<uint16_t> indices;
    buildUnitSphereGeometry(16, 10, verts, indices);
    _sphereMesh.vb = _device->createBuffer(rhi::BufferUsage::Vertex, verts.data(), verts.size() * sizeof(Vertex));
    _sphereMesh.ib = _device->createBuffer(rhi::BufferUsage::Index, indices.data(), indices.size() * sizeof(uint16_t));
    _sphereMesh.indexCount = static_cast<uint32_t>(indices.size());

    resize(_device->swapchain()->width(), _device->swapchain()->height());
}

void ArenaRenderer::rebuildFighterMesh(const FighterSpec& spec) {
    std::vector<Vertex> verts;
    std::vector<uint16_t> indices;
    buildVerticalCapsuleGeometry(spec.capsuleRadius, spec.capsuleHalfSegment, 16, 6, verts, indices);
    _capsuleMesh.vb = _device->createBuffer(rhi::BufferUsage::Vertex, verts.data(), verts.size() * sizeof(Vertex));
    _capsuleMesh.ib = _device->createBuffer(rhi::BufferUsage::Index, indices.data(), indices.size() * sizeof(uint16_t));
    _capsuleMesh.indexCount = static_cast<uint32_t>(indices.size());
}

void ArenaRenderer::resize(uint32_t width, uint32_t height) {
    _fbW = std::max(1u, width);
    _fbH = std::max(1u, height);
    _depthTex = createDepthTexture(_device, _fbW, _fbH);
}

void ArenaRenderer::render(const SimState& prevSim, const SimState& currSim, const SimConfig& config,
                           float alpha, EntityId viewerEntityId, bool showHurtboxes) {
    _device->runFrame([&]() {
        rhi::ICommandList* cmd = _device->beginFrame();
        if (!cmd) return;

        cmd->begin();

        rhi::RenderPassDesc pass{};
        pass.colorTarget = nullptr;
        pass.depthTarget = _depthTex.get();
        pass.clearColor = true;
        pass.clearValue = {0.11f, 0.13f, 0.18f, 1.0f};
        pass.clearDepth = true;
        pass.clearDepthValue = 1.0f;
        pass.width = _fbW;
        pass.height = _fbH;
        cmd->beginRenderPass(pass);

        cmd->setViewport(0.0f, 0.0f, static_cast<float>(_fbW), static_cast<float>(_fbH));
        cmd->setScissor(0, 0, _fbW, _fbH);

        Vec3 focus{0.0f, 0.75f, 0.0f};
        if (const auto* vCurr = findFighterById(currSim, viewerEntityId)) {
            const auto* vPrev = findFighterById(prevSim, viewerEntityId);
            const Vec3 vp = vPrev ? Vec3::lerp(vPrev->pos, vCurr->pos, alpha) : vCurr->pos;
            focus = {vp.x * 0.35f, 0.75f, vp.z * 0.35f};
        }

        const Vec3 camPos = {focus.x, 8.8f, focus.z + 11.8f};
        const Matrix4x4 view = Matrix4x4::lookAt(camPos, focus, {0.0f, 1.0f, 0.0f});
        const float aspect = static_cast<float>(_fbW) / static_cast<float>(std::max(1u, _fbH));
        const Matrix4x4 proj = Matrix4x4::perspective(45.0f * kPi / 180.0f, aspect, 0.1f, 100.0f);
        const Vec3 lightDir = Vec3{0.45f, 0.85f, 0.4f}.normalized();

        auto drawMesh = [&](rhi::IPipelineState* pso, const Mesh& mesh, float shadingMode,
                            const Matrix4x4& model, const std::array<float, 3>& rgb) {
            cmd->setPipeline(pso);
            cmd->setVertexBuffer(mesh.vb.get());
            cmd->setIndexBuffer(mesh.ib.get());
            SceneUniforms u{};
            u.modelMatrix = model;
            u.viewMatrix = view;
            u.projectionMatrix = proj;
            u.lightDirIntensity = {lightDir.x, lightDir.y, lightDir.z, 1.15f};
            u.cameraPosMode = {camPos.x, camPos.y, camPos.z, shadingMode};
            u.materialParams = {0.5f, 0.0f, 1.0f, 1.0f};
            u.colorOverride = {rgb[0], rgb[1], rgb[2], 1.0f};
            cmd->setUniform(&u, sizeof(u));
            cmd->drawIndexed(mesh.indexCount);
        };

        // Arena floor (top surface at y = 0)
        const float arenaSpan = config.fighter.arenaHalfExtent * 2.0f + 1.0f;
        const Matrix4x4 floorModel = Matrix4x4::multiply(
            Matrix4x4::translation(0.0f, -0.25f, 0.0f),
            Matrix4x4::scale(arenaSpan, 0.5f, arenaSpan)
        );
        drawMesh(_solidPso.get(), _cubeMesh, 1.0f, floorModel, {0.32f, 0.36f, 0.42f});

        // Solid fighters: shared root = T(p) * R(yaw) for capsule body + child visor
        const float fighterHeight = computeFighterHurtbox(Vec3{}, config.fighter).totalHeight();
        const Matrix4x4 visorLocal = Matrix4x4::multiply(
            Matrix4x4::translation(0.0f, fighterHeight * 0.72f, config.fighter.capsuleRadius * 0.92f),
            Matrix4x4::scale(0.42f, 0.18f, 0.14f)
        );

        for (uint32_t i = 0; i < kMaxPlayers; ++i) {
            const auto& curr = currSim.fighters[i];
            if (!curr.active) continue;

            const Vec3 p = interpolatedFighterPos(prevSim, currSim, i, alpha);
            const float yaw = interpolatedFighterYaw(prevSim, currSim, i, alpha);
            const Matrix4x4 root = Matrix4x4::multiply(
                Matrix4x4::translation(p.x, p.y, p.z),
                Matrix4x4::rotationY(yaw)
            );

            std::array<float, 3> color = kSlotColors[i % kSlotColors.size()];
            if (curr.action == FighterAction::Hitstun) {
                color = kHitstunColor;
            } else if (curr.action == FighterAction::Run) {
                color = kRunColor;
            } else if (curr.action == FighterAction::Attack) {
                color = {
                    std::min(1.0f, color[0] + 0.25f),
                    std::min(1.0f, color[1] + 0.25f),
                    std::min(1.0f, color[2] + 0.25f)
                };
            }

            drawMesh(_solidPso.get(), _capsuleMesh, 1.0f, root, color);
            drawMesh(_solidPso.get(), _cubeMesh, 1.0f, Matrix4x4::multiply(root, visorLocal), {0.95f, 0.97f, 1.0f});
        }

        // Wireframe combat debug overlays (exact VerticalCapsule hurtbox + Sphere hitbox)
        for (uint32_t i = 0; i < kMaxPlayers; ++i) {
            const auto& curr = currSim.fighters[i];
            if (!curr.active) continue;
            const Vec3 p = interpolatedFighterPos(prevSim, currSim, i, alpha);

            if (showHurtboxes) {
                const auto& hurtColor = (curr.action == FighterAction::Hitstun)
                                            ? kHitstunColor
                                            : kHurtboxColor;
                const Matrix4x4 hurtModel = Matrix4x4::multiply(
                    Matrix4x4::translation(p.x, p.y, p.z),
                    Matrix4x4::scale(1.03f, 1.01f, 1.03f)
                );
                drawMesh(_wirePso.get(), _capsuleMesh, 0.0f, hurtModel, hurtColor);
            }

            Sphere hitbox{};
            if (computeActiveHitbox(curr, p, config.basicAttack, hitbox)) {
                const Matrix4x4 hitModel = Matrix4x4::multiply(
                    Matrix4x4::translation(hitbox.center.x, hitbox.center.y, hitbox.center.z),
                    Matrix4x4::scale(hitbox.radius, hitbox.radius, hitbox.radius)
                );
                drawMesh(_wirePso.get(), _sphereMesh, 0.0f, hitModel, kHitboxColor);
            }
        }

        cmd->endRenderPass();
        cmd->end();
        _device->endFrameAndPresent();
    });
}

} // namespace nung
