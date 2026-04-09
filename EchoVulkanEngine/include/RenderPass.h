#pragma once

#include "engine_device.h"
#include "SwapChain.h"

class RenderPass
{
public:
    RenderPass(EngineDevice& device, SwapChain& swapChain);
    ~RenderPass() = default;

    RenderPass(const RenderPass&) = delete;
    RenderPass& operator=(const RenderPass&) = delete;
    RenderPass(RenderPass&&) = delete;
    RenderPass& operator=(RenderPass&&) = delete;

    const vk::raii::RenderPass& GetRenderPass() const { return renderPass; }
    VkRenderPass GetVkRenderPass() const { return static_cast<VkRenderPass>(*renderPass); }

private:
    void CreateRenderPass();

private:
    EngineDevice& m_Device;
    SwapChain& m_SwapChain;
    vk::raii::RenderPass renderPass{ nullptr };
};
