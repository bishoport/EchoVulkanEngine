#include "engine_device.h"

#include <cstring>
#include <iostream>
#include <sstream>
#include <set>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
    // ============================================================
    // Callback global que recibe mensajes de validación de Vulkan.
    // ============================================================
    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData)
    {
        std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;
        return VK_FALSE;
    }

    std::string FormatApiVersion(uint32_t version)
    {
        std::ostringstream stream;
        stream
            << VK_API_VERSION_MAJOR(version)
            << '.'
            << VK_API_VERSION_MINOR(version)
            << '.'
            << VK_API_VERSION_PATCH(version);
        return stream.str();
    }
}

// ============================================================
// Constructor
//
// Aquí se ejecuta toda la cadena base de inicialización de Vulkan.
// ============================================================
EngineDevice::EngineDevice(Window& window) : window{ window }
{
    createInstance();
    setupDebugMessenger();
    createSurface();
    pickPhysicalDevice();
    createLogicalDevice();
    createCommandPool();
}

// ============================================================
// Destructor
//
// Con vk::raii el cleanup real queda delegado a los wrappers.
// ============================================================
EngineDevice::~EngineDevice() = default;

// ============================================================
// Crear la instancia Vulkan.
//
// La instancia representa la conexión de alto nivel con la API.
// Aquí activamos extensiones y, si procede, validation layers.
// ============================================================
void EngineDevice::createInstance()
{
    if (enableValidationLayers && !checkValidationLayerSupport())
    {
        throw std::runtime_error("validation layers requested, but not available!");
    }

    const uint32_t availableApiVersion = vk::enumerateInstanceVersion();
    if (availableApiVersion < EchoVulkanConfig::REQUIRED_VULKAN_API_VERSION)
    {
        throw std::runtime_error(
            "Vulkan 1.3 is required, but the instance loader only supports Vulkan " +
            FormatApiVersion(availableApiVersion) + '.');
    }

    std::cout
        << "Requested Vulkan API: "
        << FormatApiVersion(EchoVulkanConfig::REQUIRED_VULKAN_API_VERSION)
        << std::endl;
    std::cout
        << "Instance loader Vulkan API: "
        << FormatApiVersion(availableApiVersion)
        << std::endl;

    constexpr vk::ApplicationInfo appInfo{
        .pApplicationName = "Echo Vulkan Engine",
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = "Echo Engine",
        .engineVersion = VK_MAKE_VERSION(1, 0, 0),
        .apiVersion = EchoVulkanConfig::REQUIRED_VULKAN_API_VERSION
    };

    // La Instance es la puerta de entrada a Vulkan. Aqui declaramos
    // la version de API deseada y las extensiones/layers de instancia.
    vk::InstanceCreateInfo createInfo{};
    createInfo.pApplicationInfo = &appInfo;

    auto extensions = getRequiredExtensions();
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();

    vk::DebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
    if (enableValidationLayers)
    {
        createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
        createInfo.ppEnabledLayerNames = validationLayers.data();

        // Permitimos recibir mensajes ya desde la creación de la instancia
        populateDebugMessengerCreateInfo(debugCreateInfo);
        createInfo.pNext = &debugCreateInfo;
    }
    else
    {
        createInfo.enabledLayerCount = 0;
        createInfo.ppEnabledLayerNames = nullptr;
        createInfo.pNext = nullptr;
    }

    instance = vk::raii::Instance(context, createInfo);

    hasGlfwRequiredInstanceExtensions();
}

// ============================================================
// Crear el debug messenger.
//
// Esto habilita los mensajes de validación en tiempo de ejecución.
// ============================================================
void EngineDevice::setupDebugMessenger()
{
    if (!enableValidationLayers)
    {
        return;
    }

    vk::DebugUtilsMessengerCreateInfoEXT createInfo{};
    populateDebugMessengerCreateInfo(createInfo);
    debugMessenger = vk::raii::DebugUtilsMessengerEXT(instance, createInfo);
}

// ============================================================
// Crear la surface Vulkan asociada a la ventana.
//
// Esto conecta Vulkan con la ventana GLFW.
// ============================================================
void EngineDevice::createSurface()
{
    VkSurfaceKHR rawSurface = VK_NULL_HANDLE;
    window.CreateWindowSurface(getInstance(), &rawSurface);

    // GLFW crea primero un handle C crudo. Lo envolvemos enseguida
    // en RAII para que su destruccion quede automatizada.
    surface_ = vk::raii::SurfaceKHR(instance, rawSurface);
}

// ============================================================
// Elegir la GPU física.
//
// Recorremos las GPUs disponibles y escogemos la primera que
// cumpla nuestros requisitos.
// ============================================================
void EngineDevice::pickPhysicalDevice()
{
    auto devices = instance.enumeratePhysicalDevices();
    if (devices.empty())
    {
        throw std::runtime_error("failed to find GPUs with Vulkan support!");
    }

    std::cout << "Device count: " << devices.size() << std::endl;

    for (auto& device : devices)
    {
        const VkPhysicalDevice rawDevice = static_cast<VkPhysicalDevice>(*device);
        if (isDeviceSuitable(rawDevice))
        {
            physicalDevice = std::move(device);
            break;
        }
    }

    if (static_cast<VkPhysicalDevice>(*physicalDevice) == VK_NULL_HANDLE)
    {
        throw std::runtime_error("failed to find a suitable GPU!");
    }

    vkGetPhysicalDeviceProperties(getPhysicalDevice(), &properties);
    std::cout << "physical device: " << properties.deviceName << std::endl;
    std::cout
        << "Selected device Vulkan API: "
        << FormatApiVersion(properties.apiVersion)
        << std::endl;
}

// ============================================================
// Crear el dispositivo lógico.
//
// El dispositivo lógico es el objeto con el que luego crearás:
// - buffers
// - imágenes
// - pipelines
// - command buffers
// etc.
// ============================================================
void EngineDevice::createLogicalDevice()
{
    QueueFamilyIndices indices = findQueueFamilies(getPhysicalDevice());

    std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
    std::set<uint32_t> uniqueQueueFamilies = {
        indices.graphicsFamily,
        indices.presentFamily
    };

    float queuePriority = 1.0f;

    for (uint32_t queueFamily : uniqueQueueFamilies)
    {
        const vk::DeviceQueueCreateInfo queueCreateInfo{
            .queueFamilyIndex = queueFamily,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority
        };
        queueCreateInfos.push_back(queueCreateInfo);
    }

    vk::StructureChain<
        vk::PhysicalDeviceFeatures2,
        vk::PhysicalDeviceVulkan11Features,
        vk::PhysicalDeviceVulkan13Features,
        vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain = {
            {
                .features = {
                    .samplerAnisotropy = VK_TRUE
                }
            },
            {
                .shaderDrawParameters = VK_TRUE
            },
            {
                // Dynamic rendering elimina la dependencia del flujo
                // clasico RenderPass + Framebuffer en la ruta activa.
                .dynamicRendering = VK_TRUE
            },
            {
                // Algunos estados, como viewport y scissor, se fijan
                // en grabacion de comandos en lugar de hornearse del todo.
                .extendedDynamicState = VK_TRUE
            }
        };

    const vk::DeviceCreateInfo createInfo{
        .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
        .queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size()),
        .pQueueCreateInfos = queueCreateInfos.data(),
        .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
        .ppEnabledExtensionNames = deviceExtensions.data(),
        .pEnabledFeatures = nullptr
    };

    device_ = vk::raii::Device(physicalDevice, createInfo);
    graphicsQueue_ = vk::raii::Queue(device_, indices.graphicsFamily, 0);
    presentQueue_ = vk::raii::Queue(device_, indices.presentFamily, 0);
}

// ============================================================
// Crear command pool.
//
// El command pool será usado para reservar command buffers.
// ============================================================
void EngineDevice::createCommandPool()
{
    QueueFamilyIndices queueFamilyIndices = findPhysicalQueueFamilies();

    const vk::CommandPoolCreateInfo poolInfo{
        .flags =
            vk::CommandPoolCreateFlagBits::eTransient |
            vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = queueFamilyIndices.graphicsFamily
    };

    commandPool = vk::raii::CommandPool(device_, poolInfo);
}

// ============================================================
// Comprobar si una GPU es adecuada para nuestro engine.
// ============================================================
bool EngineDevice::isDeviceSuitable(VkPhysicalDevice device)
{
    QueueFamilyIndices indices = findQueueFamilies(device);

    bool extensionsSupported = checkDeviceExtensionSupport(device);

    bool swapChainAdequate = false;
    if (extensionsSupported)
    {
        SwapChainSupportDetails swapChainSupport = querySwapChainSupport(device);
        swapChainAdequate =
            !swapChainSupport.formats.empty() &&
            !swapChainSupport.presentModes.empty();
    }

    // Vulkan no asume que una feature exista por "ser una GPU moderna".
    // Hay que consultarla de forma explicita y solo usarla si esta soportada.
    VkPhysicalDeviceFeatures2 supportedFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2
    };
    VkPhysicalDeviceVulkan11Features vulkan11Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES
    };
    VkPhysicalDeviceVulkan13Features vulkan13Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES
    };
    VkPhysicalDeviceExtendedDynamicStateFeaturesEXT extendedDynamicStateFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT
    };

    supportedFeatures.pNext = &vulkan11Features;
    vulkan11Features.pNext = &vulkan13Features;
    vulkan13Features.pNext = &extendedDynamicStateFeatures;
    vkGetPhysicalDeviceFeatures2(device, &supportedFeatures);

    VkPhysicalDeviceProperties deviceProperties{};
    vkGetPhysicalDeviceProperties(device, &deviceProperties);

    return indices.isComplete() &&
        extensionsSupported &&
        swapChainAdequate &&
        deviceProperties.apiVersion >= EchoVulkanConfig::REQUIRED_VULKAN_API_VERSION &&
        supportedFeatures.features.samplerAnisotropy &&
        vulkan11Features.shaderDrawParameters &&
        vulkan13Features.dynamicRendering &&
        extendedDynamicStateFeatures.extendedDynamicState;
}

// ============================================================
// Obtener las extensiones requeridas por GLFW y por el sistema
// de validación.
// ============================================================
std::vector<const char*> EngineDevice::getRequiredExtensions()
{
    uint32_t glfwExtensionCount = 0;
    auto glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

    if (enableValidationLayers)
    {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    return extensions;
}

// ============================================================
// Comprobar que las validation layers pedidas existen.
// ============================================================
bool EngineDevice::checkValidationLayerSupport()
{
    uint32_t layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

    std::vector<VkLayerProperties> availableLayers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

    for (const char* layerName : validationLayers)
    {
        bool layerFound = false;

        for (const auto& layerProperties : availableLayers)
        {
            if (std::strcmp(layerName, layerProperties.layerName) == 0)
            {
                layerFound = true;
                break;
            }
        }

        if (!layerFound)
        {
            return false;
        }
    }

    return true;
}

// ============================================================
// Buscar familias de colas para una GPU concreta.
// ============================================================
QueueFamilyIndices EngineDevice::findQueueFamilies(VkPhysicalDevice device)
{
    QueueFamilyIndices indices{};

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

    for (uint32_t i = 0; i < queueFamilyCount; ++i)
    {
        const auto& queueFamily = queueFamilies[i];

        if (queueFamily.queueCount > 0 &&
            (queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT))
        {
            indices.graphicsFamily = i;
            indices.graphicsFamilyHasValue = true;
        }

        VkBool32 presentSupport = VK_FALSE;

        // Una queue family puede ejecutar graficos y aun asi no poder
        // presentar sobre esta surface concreta. Son capacidades distintas.
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface(), &presentSupport);

        if (queueFamily.queueCount > 0 && presentSupport)
        {
            indices.presentFamily = i;
            indices.presentFamilyHasValue = true;
        }

        if (indices.isComplete())
        {
            break;
        }
    }

    return indices;
}

// ============================================================
// Configurar estructura de creación del debug messenger.
// ============================================================
void EngineDevice::populateDebugMessengerCreateInfo(vk::DebugUtilsMessengerCreateInfoEXT& createInfo)
{
    createInfo = vk::DebugUtilsMessengerCreateInfoEXT{
        .messageSeverity =
            vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
            vk::DebugUtilsMessageSeverityFlagBitsEXT::eError,
        .messageType =
            vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
            vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation |
            vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance,
        .pfnUserCallback = reinterpret_cast<vk::PFN_DebugUtilsMessengerCallbackEXT>(debugCallback),
        .pUserData = nullptr
    };
}

// ============================================================
// Verificar que las extensiones requeridas están realmente
// disponibles en la instancia.
// ============================================================
void EngineDevice::hasGlfwRequiredInstanceExtensions()
{
    uint32_t extensionCount = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> extensions(extensionCount);
    vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, extensions.data());

    std::cout << "available extensions:" << std::endl;

    std::unordered_set<std::string> available;
    for (const auto& extension : extensions)
    {
        std::cout << "\t" << extension.extensionName << std::endl;
        available.insert(extension.extensionName);
    }

    std::cout << "required extensions:" << std::endl;

    auto requiredExtensions = getRequiredExtensions();
    for (const auto& required : requiredExtensions)
    {
        std::cout << "\t" << required << std::endl;

        if (available.find(required) == available.end())
        {
            throw std::runtime_error("Missing required GLFW extension");
        }
    }
}

// ============================================================
// Verificar si una GPU soporta las extensiones de dispositivo
// que necesitamos.
// ============================================================
bool EngineDevice::checkDeviceExtensionSupport(VkPhysicalDevice device)
{
    uint32_t extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(
        device,
        nullptr,
        &extensionCount,
        availableExtensions.data());

    std::set<std::string> requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());

    for (const auto& extension : availableExtensions)
    {
        requiredExtensions.erase(extension.extensionName);
    }

    return requiredExtensions.empty();
}

// ============================================================
// Consultar soporte de swapchain para una GPU concreta.
// ============================================================
SwapChainSupportDetails EngineDevice::querySwapChainSupport(VkPhysicalDevice device)
{
    SwapChainSupportDetails details{};

    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface(), &details.capabilities);

    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface(), &formatCount, nullptr);

    if (formatCount != 0)
    {
        details.formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(
            device,
            surface(),
            &formatCount,
            details.formats.data());
    }

    uint32_t presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface(), &presentModeCount, nullptr);

    if (presentModeCount != 0)
    {
        details.presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(
            device,
            surface(),
            &presentModeCount,
            details.presentModes.data());
    }

    return details;
}

// ============================================================
// Buscar un formato compatible entre una lista de candidatos.
// ============================================================
VkFormat EngineDevice::findSupportedFormat(
    const std::vector<VkFormat>& candidates,
    VkImageTiling tiling,
    VkFormatFeatureFlags features)
{
    for (VkFormat format : candidates)
    {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(getPhysicalDevice(), format, &props);

        if (tiling == VK_IMAGE_TILING_LINEAR &&
            (props.linearTilingFeatures & features) == features)
        {
            return format;
        }

        if (tiling == VK_IMAGE_TILING_OPTIMAL &&
            (props.optimalTilingFeatures & features) == features)
        {
            return format;
        }
    }

    throw std::runtime_error("failed to find supported format!");
}

// ============================================================
// Buscar un tipo de memoria compatible.
// ============================================================
uint32_t EngineDevice::findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties)
{
    VkPhysicalDeviceMemoryProperties memProperties{};
    vkGetPhysicalDeviceMemoryProperties(getPhysicalDevice(), &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
    {
        if ((typeFilter & (1 << i)) &&
            (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
        {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}

// ============================================================
// Crear buffer + reservar memoria + enlazarla.
// ============================================================
void EngineDevice::createBuffer(
    VkDeviceSize size,
    VkBufferUsageFlags usage,
    VkMemoryPropertyFlags properties,
    VkBuffer& buffer,
    VkDeviceMemory& bufferMemory)
{
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device(), &bufferInfo, nullptr, &buffer) != VK_SUCCESS)
    {
        throw std::runtime_error("failed to create buffer!");
    }

    VkMemoryRequirements memRequirements{};
    vkGetBufferMemoryRequirements(device(), buffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties);

    if (vkAllocateMemory(device(), &allocInfo, nullptr, &bufferMemory) != VK_SUCCESS)
    {
        throw std::runtime_error("failed to allocate buffer memory!");
    }

    vkBindBufferMemory(device(), buffer, bufferMemory, 0);
}

// ============================================================
// Reservar un command buffer temporal de un solo uso.
// ============================================================
vk::raii::CommandBuffer EngineDevice::beginSingleTimeCommands()
{
    const vk::CommandBufferAllocateInfo allocInfo{
        .commandPool = *commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1
    };

    auto commandBuffers = device_.allocateCommandBuffers(allocInfo);
    vk::raii::CommandBuffer commandBuffer = std::move(commandBuffers.front());

    const vk::CommandBufferBeginInfo beginInfo{
        .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit
    };

    commandBuffer.begin(beginInfo);
    return commandBuffer;
}

// ============================================================
// Finalizar y enviar un command buffer temporal.
// ============================================================
void EngineDevice::endSingleTimeCommands(const vk::raii::CommandBuffer& commandBuffer)
{
    commandBuffer.end();

    const vk::CommandBuffer rawCommandBuffer = *commandBuffer;
    const vk::SubmitInfo submitInfo{
        .commandBufferCount = 1,
        .pCommandBuffers = &rawCommandBuffer
    };

    // Este helper esta pensado para trabajo corto e inmediato.
    // Por eso envia el command buffer y espera a que termine.
    GetGraphicsQueue().submit(submitInfo, nullptr);
    GetGraphicsQueue().waitIdle();
}

// ============================================================
// Copiar datos de un buffer a otro.
// ============================================================
void EngineDevice::copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size)
{
    vk::raii::CommandBuffer commandBuffer = beginSingleTimeCommands();

    const vk::BufferCopy copyRegion{
        .srcOffset = 0,
        .dstOffset = 0,
        .size = size
    };

    commandBuffer.copyBuffer(srcBuffer, dstBuffer, copyRegion);

    endSingleTimeCommands(commandBuffer);
}

// ============================================================
// Copiar datos desde un buffer hacia una imagen.
// ============================================================
void EngineDevice::copyBufferToImage(
    VkBuffer buffer,
    VkImage image,
    uint32_t width,
    uint32_t height,
    uint32_t layerCount)
{
    vk::raii::CommandBuffer commandBuffer = beginSingleTimeCommands();

    const vk::BufferImageCopy region{
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = {
            .aspectMask = vk::ImageAspectFlagBits::eColor,
            .mipLevel = 0,
            .baseArrayLayer = 0,
            .layerCount = layerCount
        },
        .imageOffset = { 0, 0, 0 },
        .imageExtent = { width, height, 1 }
    };

    commandBuffer.copyBufferToImage(
        buffer,
        image,
        vk::ImageLayout::eTransferDstOptimal,
        region);

    endSingleTimeCommands(commandBuffer);
}

// ============================================================
// Crear imagen, reservar memoria y enlazarla.
// ============================================================
void EngineDevice::createImageWithInfo(
    const VkImageCreateInfo& imageInfo,
    VkMemoryPropertyFlags properties,
    VkImage& image,
    VkDeviceMemory& imageMemory)
{
    if (vkCreateImage(device(), &imageInfo, nullptr, &image) != VK_SUCCESS)
    {
        throw std::runtime_error("failed to create image!");
    }

    VkMemoryRequirements memRequirements{};
    vkGetImageMemoryRequirements(device(), image, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties);

    if (vkAllocateMemory(device(), &allocInfo, nullptr, &imageMemory) != VK_SUCCESS)
    {
        throw std::runtime_error("failed to allocate image memory!");
    }

    if (vkBindImageMemory(device(), image, imageMemory, 0) != VK_SUCCESS)
    {
        throw std::runtime_error("failed to bind image memory!");
    }
}
