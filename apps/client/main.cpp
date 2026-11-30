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
#include "sim/SimState.hpp"

namespace {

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

Vec3 lerpVec3(const Vec3& a, const Vec3& b, float t) noexcept {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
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
    return in;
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
        "NungEngine — M1a-1 Arena (WASD Move, Space Jump)",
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

    rhi::PipelineDesc solidDesc{};
    solidDesc.passKind = rhi::ShaderPassKind::Scene;
    solidDesc.colorFormat = device->swapchain()->format();
    solidDesc.depthFormat = rhi::TextureFormat::Depth32F;
    solidDesc.hasDepth = true;
    solidDesc.sampleCount = 1;
    solidDesc.cullMode = rhi::CullMode::Back;
    solidDesc.fillMode = rhi::FillMode::Solid;
    solidDesc.depthTest = true;
    solidDesc.depthWrite = true;
    solidDesc.blendEnable = false;
    auto solidPso = device->createPipeline(solidDesc);

    uint32_t fbW = device->swapchain()->width();
    uint32_t fbH = device->swapchain()->height();
    auto depthTex = createDepthTexture(device.get(), fbW, fbH);

    nung::SimState currSim = nung::createInitialSimState();
    nung::SimState prevSim = currSim;
    nung::EntityId viewerEntityId = currSim.fighters[0].id;
    nung::PresentationEventQueue eventQueue{};

    uint64_t lastCounter = SDL_GetPerformanceCounter();
    const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());
    double accumulator = 0.0;
    bool running = true;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE) {
                running = false;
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
        double frameDt = static_cast<double>(now - lastCounter) / perfFreq;
        lastCounter = now;
        accumulator = std::min(accumulator + frameDt, nung::kFixedDt * 4.0);

        while (accumulator >= nung::kFixedDt) {
            prevSim = currSim;
            nung::TickInputs tickInputs{};
            tickInputs.slots[0].frame = pollLocalInput();
            tickInputs.slots[1].frame = {};
            eventQueue.clear();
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
            cmd->setPipeline(solidPso.get());
            cmd->setVertexBuffer(cubeVB.get());
            cmd->setIndexBuffer(cubeIB.get());

            Vec3 focus{0.0f, 0.5f, 0.0f};
            if (const auto* vCurr = nung::findFighterById(currSim, viewerEntityId)) {
                const auto* vPrev = nung::findFighterById(prevSim, viewerEntityId);
                Vec3 vp = vPrev ? lerpVec3(vPrev->pos, vCurr->pos, alpha) : vCurr->pos;
                focus = {vp.x * 0.35f, 0.5f, vp.z * 0.35f};
            }

            const Vec3 camPos = {focus.x, 8.5f, focus.z + 11.5f};
            const Matrix4x4 view = Matrix4x4::lookAt(camPos, focus, {0.0f, 1.0f, 0.0f});
            const float aspect = static_cast<float>(fbW) / static_cast<float>(std::max(1u, fbH));
            const Matrix4x4 proj = Matrix4x4::perspective(45.0f * 3.14159265f / 180.0f, aspect, 0.1f, 100.0f);
            const Vec3 lightDir = Vec3{0.45f, 0.85f, 0.4f}.normalized();

            auto drawBox = [&](const Vec3& center, const Vec3& size, float yaw, const std::array<float, 3>& rgb) {
                SceneUniforms u{};
                Matrix4x4 s = Matrix4x4::scale(size.x, size.y, size.z);
                Matrix4x4 r = Matrix4x4::rotationY(yaw);
                Matrix4x4 t = Matrix4x4::translation(center.x, center.y, center.z);
                u.modelMatrix = Matrix4x4::multiply(t, Matrix4x4::multiply(r, s));
                u.viewMatrix = view;
                u.projectionMatrix = proj;
                u.lightDirIntensity = {lightDir.x, lightDir.y, lightDir.z, 1.15f};
                u.cameraPosMode = {camPos.x, camPos.y, camPos.z, 1.0f};
                u.materialParams = {0.5f, 0.0f, 1.0f, 1.0f};
                u.colorOverride = {rgb[0], rgb[1], rgb[2], 1.0f};
                cmd->setUniform(&u, sizeof(u));
                cmd->drawIndexed(static_cast<uint32_t>(kCubeIndices.size()));
            };

            // Arena floor
            drawBox({0.0f, -0.25f, 0.0f}, {16.0f, 0.5f, 16.0f}, 0.0f, {0.32f, 0.36f, 0.42f});

            // Active fighters
            const std::array<std::array<float, 3>, nung::kMaxPlayers> kSlotColors = {{
                {0.20f, 0.55f, 0.95f},
                {0.95f, 0.48f, 0.18f},
                {0.25f, 0.82f, 0.45f},
                {0.85f, 0.30f, 0.85f},
            }};

            for (uint32_t i = 0; i < nung::kMaxPlayers; ++i) {
                const auto& curr = currSim.fighters[i];
                if (!curr.active) continue;
                const auto& prev = prevSim.fighters[i];
                Vec3 p = (prev.active && prev.id == curr.id) ? lerpVec3(prev.pos, curr.pos, alpha) : curr.pos;
                drawBox(p, {0.9f, 1.0f, 0.9f}, curr.facingYaw, kSlotColors[i]);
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
