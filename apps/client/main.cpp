#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>

#include "core/Math3D.hpp"
#include "core/Types.hpp"
#include "rhi/Rhi.hpp"
#include "rhi/SceneGeometry.hpp"
#include "sim/Combat.hpp"
#include "sim/SimState.hpp"

namespace {

constexpr std::array<float, 3> kHitstunColor = {1.0f, 0.85f, 0.20f};
constexpr std::array<float, 3> kHurtboxColor = {0.25f, 0.95f, 0.45f};
constexpr std::array<float, 3> kHitboxColor  = {1.0f, 0.15f, 0.15f};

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

nung::InputFrame pollLocalInput() {
    const bool* keys = SDL_GetKeyboardState(nullptr);
    nung::InputFrame in{};
    int x = 0;
    int z = 0;
    if (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT])  x -= 127;
    if (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) x += 127;
    if (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP])    z -= 127;
    if (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN])  z += 127;
    in.moveX = static_cast<int8_t>(std::clamp(x, -127, 127));
    in.moveZ = static_cast<int8_t>(std::clamp(z, -127, 127));
    if (keys[SDL_SCANCODE_SPACE]) in.buttons |= nung::kBtnJump;
    if (keys[SDL_SCANCODE_J])     in.buttons |= nung::kBtnAttack;
    if (keys[SDL_SCANCODE_K])     in.buttons |= nung::kBtnGuard;
    if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) in.buttons |= nung::kBtnDash;
    return in;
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

Vec3 interpolatedFighterPos(const nung::SimState& prevSim, const nung::SimState& currSim,
                            uint32_t slot, float alpha) noexcept {
    const auto& curr = currSim.fighters[slot];
    const auto& prev = prevSim.fighters[slot];
    if (prev.active && prev.id == curr.id) {
        return Vec3::lerp(prev.pos, curr.pos, alpha);
    }
    return curr.pos;
}

} // namespace

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "NungEngine — Arena (WASD Walk, Double-Tap/Shift Run, Space Jump, J Attack, H Hurtbox)",
        1280, 720,
        SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    auto device = rhi::createMetalDevice(window, {});
    auto cubeVB = device->createBuffer(rhi::BufferUsage::Vertex, kCubeVertices.data(),
                                       kCubeVertices.size() * sizeof(Vertex));
    auto cubeIB = device->createBuffer(rhi::BufferUsage::Index, kCubeIndices.data(),
                                       kCubeIndices.size() * sizeof(uint16_t));

    const rhi::TextureFormat swapFmt = device->swapchain()->format();
    auto solidPso = device->createPipeline(makeScenePipelineDesc(swapFmt, false));
    auto wirePso = device->createPipeline(makeScenePipelineDesc(swapFmt, true));

    uint32_t fbW = device->swapchain()->width();
    uint32_t fbH = device->swapchain()->height();
    auto depthTex = createDepthTexture(device.get(), fbW, fbH);

    nung::SimState currSim = nung::createInitialSimState();
    nung::SimState prevSim = currSim;
    const nung::EntityId viewerEntityId = currSim.fighters[0].id;
    nung::PresentationEventQueue eventQueue{};
    bool showHurtboxes = true;

    uint64_t lastCounter = SDL_GetPerformanceCounter();
    const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());
    double accumulator = 0.0;
    bool running = true;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE) {
                    running = false;
                } else if (ev.key.key == SDLK_H && !ev.key.repeat) {
                    showHurtboxes = !showHurtboxes;
                }
            } else if (ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                int nw = 0, nh = 0;
                SDL_GetWindowSizeInPixels(window, &nw, &nh);
                if (nw > 0 && nh > 0) {
                    device->waitIdle();
                    fbW = static_cast<uint32_t>(nw);
                    fbH = static_cast<uint32_t>(nh);
                    device->swapchain()->resize(fbW, fbH);
                    depthTex = createDepthTexture(device.get(), fbW, fbH);
                }
            }
        }

        const uint64_t now = SDL_GetPerformanceCounter();
        const double frameDt = static_cast<double>(now - lastCounter) / perfFreq;
        lastCounter = now;
        accumulator = std::min(accumulator + frameDt, nung::kFixedDt * 4.0);

        eventQueue.clear();
        while (accumulator >= nung::kFixedDt) {
            prevSim = currSim;
            nung::TickInputs tickInputs{};
            tickInputs.slots[0].frame = pollLocalInput();
            tickInputs.slots[1].frame = {};
            currSim = nung::step(prevSim, tickInputs, &eventQueue);
            accumulator -= nung::kFixedDt;
        }

        const float alpha = static_cast<float>(accumulator / nung::kFixedDt);

        device->runFrame([&]() {
            rhi::ICommandList* cmd = device->beginFrame();
            if (!cmd) return;

            cmd->begin();

            rhi::RenderPassDesc pass{};
            pass.colorTarget = nullptr;
            pass.depthTarget = depthTex.get();
            pass.clearColor = true;
            pass.clearValue = {0.11f, 0.13f, 0.18f, 1.0f};
            pass.clearDepth = true;
            pass.clearDepthValue = 1.0f;
            pass.width = fbW;
            pass.height = fbH;
            cmd->beginRenderPass(pass);

            cmd->setViewport(0.0f, 0.0f, static_cast<float>(fbW), static_cast<float>(fbH));
            cmd->setScissor(0, 0, fbW, fbH);
            cmd->setVertexBuffer(cubeVB.get());
            cmd->setIndexBuffer(cubeIB.get());

            Vec3 focus{0.0f, 0.5f, 0.0f};
            if (const auto* vCurr = nung::findFighterById(currSim, viewerEntityId)) {
                const auto* vPrev = nung::findFighterById(prevSim, viewerEntityId);
                const Vec3 vp = vPrev ? Vec3::lerp(vPrev->pos, vCurr->pos, alpha) : vCurr->pos;
                focus = {vp.x * 0.35f, 0.5f, vp.z * 0.35f};
            }

            const Vec3 camPos = {focus.x, 8.5f, focus.z + 11.5f};
            const Matrix4x4 view = Matrix4x4::lookAt(camPos, focus, {0.0f, 1.0f, 0.0f});
            const float aspect = static_cast<float>(fbW) / static_cast<float>(std::max(1u, fbH));
            const Matrix4x4 proj = Matrix4x4::perspective(45.0f * 3.14159265f / 180.0f, aspect, 0.1f, 100.0f);
            const Vec3 lightDir = Vec3{0.45f, 0.85f, 0.4f}.normalized();

            auto drawBox = [&](rhi::IPipelineState* pso, float shadingMode, const Vec3& center,
                               const Vec3& size, float yaw, const std::array<float, 3>& rgb) {
                cmd->setPipeline(pso);
                SceneUniforms u{};
                const Matrix4x4 s = Matrix4x4::scale(size.x, size.y, size.z);
                const Matrix4x4 r = Matrix4x4::rotationY(yaw);
                const Matrix4x4 t = Matrix4x4::translation(center.x, center.y, center.z);
                u.modelMatrix = Matrix4x4::multiply(t, Matrix4x4::multiply(r, s));
                u.viewMatrix = view;
                u.projectionMatrix = proj;
                u.lightDirIntensity = {lightDir.x, lightDir.y, lightDir.z, 1.15f};
                u.cameraPosMode = {camPos.x, camPos.y, camPos.z, shadingMode};
                u.materialParams = {0.5f, 0.0f, 1.0f, 1.0f};
                u.colorOverride = {rgb[0], rgb[1], rgb[2], 1.0f};
                cmd->setUniform(&u, sizeof(u));
                cmd->drawIndexed(static_cast<uint32_t>(kCubeIndices.size()));
            };

            // Arena floor
            drawBox(solidPso.get(), 1.0f, {0.0f, -0.25f, 0.0f}, {16.0f, 0.5f, 16.0f}, 0.0f, {0.32f, 0.36f, 0.42f});

            const std::array<std::array<float, 3>, nung::kMaxPlayers> kSlotColors = {{
                {0.20f, 0.55f, 0.95f},
                {0.95f, 0.48f, 0.18f},
                {0.25f, 0.82f, 0.45f},
                {0.85f, 0.30f, 0.85f},
            }};

            // Solid fighters (AABB-aligned body + small front visor showing facingYaw)
            for (uint32_t i = 0; i < nung::kMaxPlayers; ++i) {
                const auto& curr = currSim.fighters[i];
                if (!curr.active) continue;
                const Vec3 p = interpolatedFighterPos(prevSim, currSim, i, alpha);

                std::array<float, 3> color = kSlotColors[i];
                if (curr.action == nung::FighterAction::Hitstun) {
                    color = kHitstunColor;
                } else if (curr.action == nung::FighterAction::Run) {
                    color = {0.15f, 0.85f, 1.0f};
                } else if (curr.action == nung::FighterAction::Attack) {
                    color = {
                        std::min(1.0f, color[0] + 0.25f),
                        std::min(1.0f, color[1] + 0.25f),
                        std::min(1.0f, color[2] + 0.25f)
                    };
                }

                const nung::Box3 hurt = nung::computeFighterHurtbox(p);
                drawBox(solidPso.get(), 1.0f, hurt.center, hurt.size, 0.0f, color);

                const Vec3 fwd = nung::forwardFromYaw(curr.facingYaw);
                const Vec3 visorPos = {p.x + fwd.x * 0.46f, p.y + 0.22f, p.z + fwd.z * 0.46f};
                drawBox(solidPso.get(), 1.0f, visorPos, {0.42f, 0.18f, 0.14f}, curr.facingYaw, {0.95f, 0.97f, 1.0f});
            }

            // Wireframe combat debug overlays (interpolated AABB, exact match with collision boxes)
            for (uint32_t i = 0; i < nung::kMaxPlayers; ++i) {
                const auto& curr = currSim.fighters[i];
                if (!curr.active) continue;
                const Vec3 p = interpolatedFighterPos(prevSim, currSim, i, alpha);

                if (showHurtboxes) {
                    const nung::Box3 hurt = nung::computeFighterHurtbox(p);
                    const auto& hurtColor = (curr.action == nung::FighterAction::Hitstun)
                                                ? kHitstunColor
                                                : kHurtboxColor;
                    drawBox(wirePso.get(), 0.0f, hurt.center,
                            {hurt.size.x + 0.04f, hurt.size.y + 0.04f, hurt.size.z + 0.04f},
                            0.0f, hurtColor);
                }

                nung::Box3 hitbox{};
                if (nung::computeActiveHitbox(curr, p, hitbox)) {
                    drawBox(wirePso.get(), 0.0f, hitbox.center, hitbox.size, 0.0f, kHitboxColor);
                }
            }

            cmd->endRenderPass();
            cmd->end();
            device->endFrameAndPresent();
        });
    }

    device->waitIdle();
    device.reset();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
