#pragma once

#include <cstdint>
#include <memory>
#include "core/Types.hpp"
#include "rhi/Rhi.hpp"
#include "sim/SimConfig.hpp"
#include "sim/SimState.hpp"

namespace nung {

class ArenaRenderer {
public:
    ArenaRenderer(rhi::IDevice* device, const SimConfig& config);

    void resize(uint32_t width, uint32_t height);
    void rebuildFighterMesh(const FighterSpec& spec);
    void render(const SimState& prevSim, const SimState& currSim, const SimConfig& config,
                float alpha, EntityId viewerEntityId, bool showHurtboxes);

private:
    struct Mesh {
        std::unique_ptr<rhi::IBuffer> vb;
        std::unique_ptr<rhi::IBuffer> ib;
        uint32_t                      indexCount = 0;
    };

    rhi::IDevice* _device = nullptr;
    std::unique_ptr<rhi::IPipelineState> _solidPso;
    std::unique_ptr<rhi::IPipelineState> _wirePso;
    std::unique_ptr<rhi::ITexture>       _depthTex;
    Mesh _cubeMesh;
    Mesh _capsuleMesh;
    Mesh _sphereMesh;
    uint32_t _fbW = 1;
    uint32_t _fbH = 1;
};

} // namespace nung
