#pragma once

#include "engine_device.h"

#include <vector>

class SwapChain
{
public:
    SwapChain(EngineDevice& device, VkExtent2D windowExtent);
    ~SwapChain();

    SwapChain(const SwapChain&) = delete;
    SwapChain& operator=(const SwapChain&) = delete;
    SwapChain(SwapChain&&) = delete;
    SwapChain& operator=(SwapChain&&) = delete;

    VkFormat GetSwapChainImageFormat() const { return swapChainImageFormat; }
    VkFormat GetDepthFormat() const { return depthFormat; }
    VkExtent2D GetSwapChainExtent() const { return swapChainExtent; }
    size_t GetImageCount() const { return swapChainImages.size(); }
    vk::Image GetImage(size_t index) const { return swapChainImages[index]; }
    VkImageView GetDepthImageView() const { return static_cast<VkImageView>(*depthImageView); }

    const std::vector<vk::raii::ImageView>& GetImageViews() const { return swapChainImageViews; }
    const vk::raii::SwapchainKHR& GetSwapChain() const { return swapChain; }
    VkSwapchainKHR GetVkSwapChain() const { return static_cast<VkSwapchainKHR>(*swapChain); }

private:
    void Init();
    void CreateSwapChain();
    void CreateImageViews();
    void CreateDepthResources();
    void TransitionDepthImageToAttachmentLayout();
    VkFormat FindDepthFormat() const;

    VkSurfaceFormatKHR ChooseSwapSurfaceFormat(
        const std::vector<VkSurfaceFormatKHR>& availableFormats);

    VkPresentModeKHR ChooseSwapPresentMode(
        const std::vector<VkPresentModeKHR>& availablePresentModes);

    VkExtent2D ChooseSwapExtent(
        const VkSurfaceCapabilitiesKHR& capabilities);

private:
    EngineDevice& m_Device;
    VkExtent2D windowExtent{};

    vk::raii::SwapchainKHR swapChain{ nullptr };
    std::vector<vk::Image> swapChainImages;
    std::vector<vk::raii::ImageView> swapChainImageViews;
    VkImage depthImage = VK_NULL_HANDLE;
    VkDeviceMemory depthImageMemory = VK_NULL_HANDLE;
    vk::raii::ImageView depthImageView{ nullptr };

    VkFormat swapChainImageFormat{};
    VkFormat depthFormat{};
    VkExtent2D swapChainExtent{};
};
