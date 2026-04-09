#include "Framebuffers.h"

Framebuffers::Framebuffers(EngineDevice& device, SwapChain& swapChain, RenderPass& renderPass)
    : m_Device(device), m_SwapChain(swapChain), m_RenderPass(renderPass)
{
    CreateFramebuffers();
}

void Framebuffers::CreateFramebuffers()
{
    const auto& imageViews = m_SwapChain.GetImageViews();
    swapChainFramebuffers.clear();
    swapChainFramebuffers.reserve(imageViews.size());

    for (const auto& imageView : imageViews)
    {
        const vk::ImageView attachments[] = {
            *imageView
        };

        const vk::FramebufferCreateInfo framebufferInfo{
            .renderPass = *m_RenderPass.GetRenderPass(),
            .attachmentCount = 1,
            .pAttachments = attachments,
            .width = m_SwapChain.GetSwapChainExtent().width,
            .height = m_SwapChain.GetSwapChainExtent().height,
            .layers = 1
        };

        swapChainFramebuffers.emplace_back(m_Device.GetDevice(), framebufferInfo);
    }
}
