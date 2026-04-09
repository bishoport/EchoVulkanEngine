#pragma once

#include "VulkanEngineConfig.h"
#include "window.h"

#include <string>
#include <vector>
#include <vulkan/vulkan_raii.hpp>

// ============================================================
// Estructura con la información de soporte de swapchain
// para una GPU concreta y una surface concreta.
// Más adelante servirá para elegir:
// - formatos de imagen
// - modos de presentación
// - capacidades de la swapchain
// ============================================================
struct SwapChainSupportDetails
{
    VkSurfaceCapabilitiesKHR capabilities{};
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};

// ============================================================
// Estructura para guardar los índices de las familias de colas.
//
// En Vulkan una GPU tiene varias "queue families".
// Nos interesa encontrar, como mínimo:
//
// - una familia con capacidad gráfica
// - una familia capaz de presentar en pantalla
//
// A veces ambas coinciden, a veces no.
// ============================================================
struct QueueFamilyIndices
{
    uint32_t graphicsFamily = 0;
    uint32_t presentFamily = 0;

    bool graphicsFamilyHasValue = false;
    bool presentFamilyHasValue = false;

    bool isComplete() const
    {
        return graphicsFamilyHasValue && presentFamilyHasValue;
    }
};

// ============================================================
// EngineDevice
//
// Esta clase encapsula la base de Vulkan necesaria para que
// el engine pueda trabajar con la GPU.
//
// Responsabilidades:
// - Crear la instancia Vulkan
// - Configurar validation layers y debug messenger
// - Crear la surface asociada a la ventana
// - Elegir la GPU física
// - Crear el dispositivo lógico
// - Obtener las colas necesarias
// - Crear el command pool
// - Ofrecer helpers para buffers, imagenes y memoria
//
// Si vienes de OpenGL, piensa en esta clase como el reemplazo explicito del
// "contexto GL" mas la seleccion de GPU. En OpenGL gran parte de esto estaba
// oculto por la API; en Vulkan debes crearlo y validarlo tu mismo.
// ============================================================
class EngineDevice
{
public:
#ifdef NDEBUG
    const bool enableValidationLayers = false;
#else
    const bool enableValidationLayers = true;
#endif

    explicit EngineDevice(Window& window);
    ~EngineDevice();

    // No copiable ni movible:
    // esta clase posee recursos Vulkan únicos.
    EngineDevice(const EngineDevice&) = delete;
    EngineDevice& operator=(const EngineDevice&) = delete;
    EngineDevice(EngineDevice&&) = delete;
    EngineDevice& operator=(EngineDevice&&) = delete;

    // --------------------------------------------------------
    // Getters de acceso a recursos principales
    // --------------------------------------------------------
    VkCommandPool getCommandPool() const { return static_cast<VkCommandPool>(*commandPool); }
    VkDevice device() const { return static_cast<VkDevice>(*device_); }
    VkSurfaceKHR surface() const { return static_cast<VkSurfaceKHR>(*surface_); }
    VkQueue graphicsQueue() const { return static_cast<VkQueue>(*graphicsQueue_); }
    VkQueue presentQueue() const { return static_cast<VkQueue>(*presentQueue_); }
    VkPhysicalDevice getPhysicalDevice() const { return static_cast<VkPhysicalDevice>(*physicalDevice); }
    VkInstance getInstance() const { return static_cast<VkInstance>(*instance); }

    const vk::raii::Instance& GetInstance() const { return instance; }
    const vk::raii::PhysicalDevice& GetPhysicalDevice() const { return physicalDevice; }
    const vk::raii::Device& GetDevice() const { return device_; }
    const vk::raii::SurfaceKHR& GetSurface() const { return surface_; }
    const vk::raii::Queue& GetGraphicsQueue() const { return graphicsQueue_; }
    const vk::raii::Queue& GetPresentQueue() const { return presentQueue_; }
    const vk::raii::CommandPool& GetCommandPoolRaii() const { return commandPool; }

    // --------------------------------------------------------
    // Helpers públicos
    // --------------------------------------------------------
    SwapChainSupportDetails getSwapChainSupport()
    {
        return querySwapChainSupport(getPhysicalDevice());
    }

    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);

    QueueFamilyIndices findPhysicalQueueFamilies()
    {
        return findQueueFamilies(getPhysicalDevice());
    }

    VkFormat findSupportedFormat(
        const std::vector<VkFormat>& candidates,
        VkImageTiling tiling,
        VkFormatFeatureFlags features);

    // --------------------------------------------------------
    // Helpers para buffers / imágenes
    // --------------------------------------------------------
    void createBuffer(
        VkDeviceSize size,
        VkBufferUsageFlags usage,
        VkMemoryPropertyFlags properties,
        VkBuffer& buffer,
        VkDeviceMemory& bufferMemory);

    vk::raii::CommandBuffer beginSingleTimeCommands();
    void endSingleTimeCommands(const vk::raii::CommandBuffer& commandBuffer);

    void copyBuffer(
        VkBuffer srcBuffer,
        VkBuffer dstBuffer,
        VkDeviceSize size);

    void copyBufferToImage(
        VkBuffer buffer,
        VkImage image,
        uint32_t width,
        uint32_t height,
        uint32_t layerCount);

    void createImageWithInfo(
        const VkImageCreateInfo& imageInfo,
        VkMemoryPropertyFlags properties,
        VkImage& image,
        VkDeviceMemory& imageMemory);

    // Propiedades de la GPU física seleccionada
    VkPhysicalDeviceProperties properties{};

private:
    // --------------------------------------------------------
    // Fases principales de inicialización
    // --------------------------------------------------------
    void createInstance();
    void setupDebugMessenger();
    void createSurface();
    void pickPhysicalDevice();
    void createLogicalDevice();
    void createCommandPool();

    // --------------------------------------------------------
    // Helpers internos
    // --------------------------------------------------------
    bool isDeviceSuitable(VkPhysicalDevice device);
    std::vector<const char*> getRequiredExtensions();
    bool checkValidationLayerSupport();
    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);
    void populateDebugMessengerCreateInfo(vk::DebugUtilsMessengerCreateInfoEXT& createInfo);
    void hasGlfwRequiredInstanceExtensions();
    bool checkDeviceExtensionSupport(VkPhysicalDevice device);
    SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device);

private:
    // --------------------------------------------------------
    // Recursos Vulkan principales
    // --------------------------------------------------------

    // Instancia principal de Vulkan
    vk::raii::Context context{};
    vk::raii::Instance instance{ nullptr };

    // Debug messenger para validación
    vk::raii::DebugUtilsMessengerEXT debugMessenger{ nullptr };

    // GPU física seleccionada
    vk::raii::PhysicalDevice physicalDevice{ nullptr };

    // Referencia a la ventana (no la poseemos, solo la usamos)
    Window& window;

    // Pool desde el que se reservan command buffers
    vk::raii::CommandPool commandPool{ nullptr };

    // Dispositivo lógico
    vk::raii::Device device_{ nullptr };

    // Surface asociada a la ventana
    vk::raii::SurfaceKHR surface_{ nullptr };

    // Colas obtenidas del dispositivo lógico
    vk::raii::Queue graphicsQueue_{ nullptr };
    vk::raii::Queue presentQueue_{ nullptr };

    // Validation layers que queremos activar en Debug
    const std::vector<const char*> validationLayers = {
        "VK_LAYER_KHRONOS_validation"
    };

    // Extensiones de dispositivo requeridas
    // Aquí ya estamos pidiendo soporte para swapchain.
    const std::vector<const char*> deviceExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };
};
