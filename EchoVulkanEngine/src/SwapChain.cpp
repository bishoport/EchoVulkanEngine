#include "SwapChain.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace
{
    bool HasStencilComponent(VkFormat format)
    {
        return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
    }
}

SwapChain::SwapChain(EngineDevice& device, VkExtent2D windowExtent)
    : m_Device(device), windowExtent(windowExtent)
{
    Init();
}

SwapChain::~SwapChain()
{
    depthImageView = nullptr;

    if (depthImage != VK_NULL_HANDLE)
    {
        vkDestroyImage(m_Device.device(), depthImage, nullptr);
        depthImage = VK_NULL_HANDLE;
    }

    if (depthImageMemory != VK_NULL_HANDLE)
    {
        vkFreeMemory(m_Device.device(), depthImageMemory, nullptr);
        depthImageMemory = VK_NULL_HANDLE;
    }
}

void SwapChain::Init()
{
    CreateSwapChain();
    CreateImageViews();
    CreateDepthResources();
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

void SwapChain::CreateDepthResources()
{
    depthFormat = FindDepthFormat();

    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = swapChainExtent.width;
    imageInfo.extent.height = swapChainExtent.height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = depthFormat;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    m_Device.createImageWithInfo(
        imageInfo,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        depthImage,
        depthImageMemory);

    vk::ImageAspectFlags aspectMask = vk::ImageAspectFlagBits::eDepth;
    if (HasStencilComponent(depthFormat))
    {
        aspectMask |= vk::ImageAspectFlagBits::eStencil;
    }

    const vk::ImageViewCreateInfo depthImageViewInfo{
        .image = depthImage,
        .viewType = vk::ImageViewType::e2D,
        .format = static_cast<vk::Format>(depthFormat),
        .subresourceRange = {
            .aspectMask = aspectMask,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        }
    };

    depthImageView = vk::raii::ImageView(m_Device.GetDevice(), depthImageViewInfo);
    TransitionDepthImageToAttachmentLayout();
}

void SwapChain::TransitionDepthImageToAttachmentLayout()
{
    vk::raii::CommandBuffer commandBuffer = m_Device.beginSingleTimeCommands();

    vk::ImageAspectFlags aspectMask = vk::ImageAspectFlagBits::eDepth;
    if (HasStencilComponent(depthFormat))
    {
        aspectMask |= vk::ImageAspectFlagBits::eStencil;
    }

    const vk::ImageMemoryBarrier barrier{
        .srcAccessMask = {},
        .dstAccessMask =
            vk::AccessFlagBits::eDepthStencilAttachmentRead |
            vk::AccessFlagBits::eDepthStencilAttachmentWrite,
        .oldLayout = vk::ImageLayout::eUndefined,
        .newLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = depthImage,
        .subresourceRange = {
            .aspectMask = aspectMask,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        }
    };

    commandBuffer.pipelineBarrier(
        vk::PipelineStageFlagBits::eTopOfPipe,
        vk::PipelineStageFlagBits::eEarlyFragmentTests,
        {},
        nullptr,
        nullptr,
        barrier);

    m_Device.endSingleTimeCommands(commandBuffer);
}

VkFormat SwapChain::FindDepthFormat() const
{
    return m_Device.findSupportedFormat(
        {
            VK_FORMAT_D32_SFLOAT,
            VK_FORMAT_D32_SFLOAT_S8_UINT,
            VK_FORMAT_D24_UNORM_S8_UINT
        },
        VK_IMAGE_TILING_OPTIMAL,
        VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}

VkSurfaceFormatKHR SwapChain::ChooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& availableFormats)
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

VkPresentModeKHR SwapChain::ChooseSwapPresentMode(const std::vector<VkPresentModeKHR>& availablePresentModes)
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

VkExtent2D SwapChain::ChooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities)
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
