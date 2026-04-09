#include "SwapChain.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

SwapChain::SwapChain(EngineDevice& device, VkExtent2D windowExtent)
    : m_Device(device), windowExtent(windowExtent)
{
    Init();
}

void SwapChain::Init()
{
    CreateSwapChain();
    CreateImageViews();
}

void SwapChain::CreateSwapChain()
{
    SwapChainSupportDetails swapChainSupport = m_Device.getSwapChainSupport();

    VkSurfaceFormatKHR surfaceFormat = ChooseSwapSurfaceFormat(swapChainSupport.formats);
    VkPresentModeKHR presentMode = ChooseSwapPresentMode(swapChainSupport.presentModes);
    VkExtent2D extent = ChooseSwapExtent(swapChainSupport.capabilities);

    // Pedimos una imagen mas que el minimo para que CPU/GPU tengan algo
    // mas de margen. Luego lo limitamos si la surface impone un maximo.
    uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;

    if (swapChainSupport.capabilities.maxImageCount > 0 &&
        imageCount > swapChainSupport.capabilities.maxImageCount)
    {
        imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    QueueFamilyIndices indices = m_Device.findPhysicalQueueFamilies();
    uint32_t queueFamilyIndices[] = {
        indices.graphicsFamily,
        indices.presentFamily
    };

    // Si graphics y present usan familias distintas, la swapchain debe
    // permitir acceso concurrente desde ambas. Si coinciden, exclusive
    // suele ser la opcion mas simple y eficiente.
    const bool concurrentSharing = indices.graphicsFamily != indices.presentFamily;

    const vk::SwapchainCreateInfoKHR createInfo{
        .surface = *m_Device.GetSurface(),
        .minImageCount = imageCount,
        .imageFormat = static_cast<vk::Format>(surfaceFormat.format),
        .imageColorSpace = static_cast<vk::ColorSpaceKHR>(surfaceFormat.colorSpace),
        .imageExtent = vk::Extent2D{ extent.width, extent.height },
        .imageArrayLayers = 1,
        .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
        .imageSharingMode = concurrentSharing ? vk::SharingMode::eConcurrent : vk::SharingMode::eExclusive,
        .queueFamilyIndexCount = concurrentSharing ? 2u : 0u,
        .pQueueFamilyIndices = concurrentSharing ? queueFamilyIndices : nullptr,
        .preTransform = static_cast<vk::SurfaceTransformFlagBitsKHR>(swapChainSupport.capabilities.currentTransform),
        .compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
        .presentMode = static_cast<vk::PresentModeKHR>(presentMode),
        .clipped = VK_TRUE,
        .oldSwapchain = nullptr
    };

    swapChain = vk::raii::SwapchainKHR(m_Device.GetDevice(), createInfo);
    swapChainImages = swapChain.getImages();

    swapChainImageFormat = surfaceFormat.format;
    swapChainExtent = extent;
}

void SwapChain::CreateImageViews()
{
    swapChainImageViews.clear();
    swapChainImageViews.reserve(swapChainImages.size());

    for (const vk::Image image : swapChainImages)
    {
        // La imagen de swapchain es el recurso bruto. La image view es la
        // vista concreta que despues enlazaremos al rendering.
        const vk::ImageViewCreateInfo createInfo{
            .image = image,
            .viewType = vk::ImageViewType::e2D,
            .format = static_cast<vk::Format>(swapChainImageFormat),
            .components = {
                vk::ComponentSwizzle::eIdentity,
                vk::ComponentSwizzle::eIdentity,
                vk::ComponentSwizzle::eIdentity,
                vk::ComponentSwizzle::eIdentity
            },
            .subresourceRange = {
                .aspectMask = vk::ImageAspectFlagBits::eColor,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer = 0,
                .layerCount = 1
            }
        };

        swapChainImageViews.emplace_back(m_Device.GetDevice(), createInfo);
    }
}

VkSurfaceFormatKHR SwapChain::ChooseSwapSurfaceFormat(
    const std::vector<VkSurfaceFormatKHR>& availableFormats)
{
    for (const auto& availableFormat : availableFormats)
    {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
            availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            return availableFormat;
        }
    }

    return availableFormats[0];
}

VkPresentModeKHR SwapChain::ChooseSwapPresentMode(
    const std::vector<VkPresentModeKHR>& availablePresentModes)
{
    for (const auto& availablePresentMode : availablePresentModes)
    {
        if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR)
        {
            return availablePresentMode;
        }
    }

    return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D SwapChain::ChooseSwapExtent(
    const VkSurfaceCapabilitiesKHR& capabilities)
{
    // Si el sistema ya fija el tamano exacto de la surface, no hay nada que elegir.
    if (capabilities.currentExtent.width != (std::numeric_limits<uint32_t>::max)())
    {
        return capabilities.currentExtent;
    }

    // En esta version del engine partimos del tamano inicial de ventana
    // y lo ajustamos al rango soportado por la surface.
    VkExtent2D actualExtent = windowExtent;

    actualExtent.width = std::clamp(
        actualExtent.width,
        capabilities.minImageExtent.width,
        capabilities.maxImageExtent.width);

    actualExtent.height = std::clamp(
        actualExtent.height,
        capabilities.minImageExtent.height,
        capabilities.maxImageExtent.height);

    return actualExtent;
}
