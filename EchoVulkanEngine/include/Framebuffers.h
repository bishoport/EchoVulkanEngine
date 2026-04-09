#pragma once

#include "engine_device.h"
#include "SwapChain.h"
#include "RenderPass.h"

#include <vector>

class Framebuffers
{
public:
    Framebuffers(EngineDevice& device, SwapChain& swapChain, RenderPass& renderPass);
    ~Framebuffers() = default;

    Framebuffers(const Framebuffers&) = delete;
    Framebuffers& operator=(const Framebuffers&) = delete;
    Framebuffers(Framebuffers&&) = delete;
    Framebuffers& operator=(Framebuffers&&) = delete;

    const vk::raii::Framebuffer& GetFramebuffer(size_t index) const { return swapChainFramebuffers[index]; }
    VkFramebuffer GetVkFramebuffer(size_t index) const { return static_cast<VkFramebuffer>(*swapChainFramebuffers[index]); }
    size_t GetCount() const { return swapChainFramebuffers.size(); }

private:
    void CreateFramebuffers();

private:
    EngineDevice& m_Device;
    SwapChain& m_SwapChain;
    RenderPass& m_RenderPass;

    std::vector<vk::raii::Framebuffer> swapChainFramebuffers;
};
