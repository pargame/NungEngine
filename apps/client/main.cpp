#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <string>

#include "ArenaRenderer.hpp"
#include "core/Types.hpp"
#include "rhi/Rhi.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

namespace {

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

} // namespace

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    const auto tuningDir = nung::resolveDefaultTuningDir();
    nung::SimConfig config{};
    std::string cfgErr;
    if (!nung::loadSimConfigFromDir(tuningDir, config, cfgErr)) {
        std::fprintf(stderr, "ERROR: failed to load tuning SSOT: %s\n", cfgErr.c_str());
        return 1;
    }
    std::printf("Loaded tuning SSOT from %s (cfgHash=0x%016" PRIx64 ")\n",
                tuningDir.string().c_str(), nung::hashSimConfig(config));

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "NungEngine — Arena (WASD Walk, Double-Tap/Shift Run, Space Jump, J Attack, H Hurtbox, R Reload JSON)",
        1280, 720,
        SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    auto device = rhi::createMetalDevice(window, {});
    nung::ArenaRenderer renderer(device.get(), config);

    nung::SimState currSim = nung::createInitialSimState(config);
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
                } else if (ev.key.key == SDLK_R && !ev.key.repeat) {
                    nung::SimConfig reloaded{};
                    std::string err;
                    if (nung::loadSimConfigFromDir(tuningDir, reloaded, err)) {
                        device->waitIdle();
                        config = reloaded;
                        renderer.rebuildFighterMesh(config.fighter);
                        std::printf("Hot-reloaded tuning JSON from %s\n", tuningDir.string().c_str());
                    } else {
                        std::fprintf(stderr, "Hot-reload failed: %s\n", err.c_str());
                    }
                }
            } else if (ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                int nw = 0, nh = 0;
                SDL_GetWindowSizeInPixels(window, &nw, &nh);
                if (nw > 0 && nh > 0) {
                    device->waitIdle();
                    const auto w = static_cast<uint32_t>(nw);
                    const auto h = static_cast<uint32_t>(nh);
                    device->swapchain()->resize(w, h);
                    renderer.resize(w, h);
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
            currSim = nung::step(prevSim, tickInputs, config, &eventQueue);
            accumulator -= nung::kFixedDt;
        }

        const float alpha = static_cast<float>(accumulator / nung::kFixedDt);
        renderer.render(prevSim, currSim, config, alpha, viewerEntityId, showHurtboxes);
    }

    device->waitIdle();
    device.reset();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
