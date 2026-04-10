#pragma once

#include <memory>
#include <string>
#include <vector>
#include <vulkan/vulkan_raii.hpp>

#include "window.h"
#include "engine_device.h"
#include "SwapChain.h"
#include "Pipeline.h"

// Application coordina el ciclo de vida completo del ejemplo:
// ventana -> contexto Vulkan -> recursos de render -> frame loop.
//
// Si vienes de OpenGL, esta clase ocupa el lugar del programa principal
// que antes inicializaba GLFW/GLAD, configuraba el estado global y hacia swap
// de buffers. La diferencia es que aqui esas responsabilidades se reparten en
// objetos explicitos y en un orden mucho mas estricto.
class Application
{
public:
    Application();
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    void Run();

private:
    void Init();
    void MainLoop();
    void Cleanup();

    void InitWindow();
    void InitVulkan();
    void CreateRenderResources();
    void LoadMeshData();
    void CreateGeometryBuffers();
    void CreateVertexBuffer();
    void CreateIndexBuffer();

    void CreateCommandBuffers();
    void RecordCommandBuffer(const vk::raii::CommandBuffer& commandBuffer, uint32_t imageIndex);
    void TransitionSwapChainImageLayout(
        const vk::raii::CommandBuffer& commandBuffer,
        uint32_t imageIndex,
        vk::ImageLayout oldLayout,
        vk::ImageLayout newLayout,
        vk::AccessFlags srcAccessMask,
        vk::AccessFlags dstAccessMask,
        vk::PipelineStageFlags srcStageMask,
        vk::PipelineStageFlags dstStageMask);
    void CreateSyncObjects();
    void DestroySyncObjects();
    void DestroyCommandBuffers();
    void DestroyGeometryBuffers();

    void WaitForCurrentFrame();
    bool AcquireNextSwapChainImage(uint32_t& imageIndex);
    void WaitForImageInFlight(uint32_t imageIndex);
    void RecordCommandBufferForImage(uint32_t imageIndex);
    void SubmitCommandBuffer(uint32_t imageIndex);
    bool PresentImage(uint32_t imageIndex);

    void DrawFrame();

private:
    static constexpr uint32_t WINDOW_WIDTH = 1280;
    static constexpr uint32_t WINDOW_HEIGHT = 720;
    static constexpr int MAX_FRAMES_IN_FLIGHT = 2;

    const std::string WINDOW_TITLE = "Echo Vulkan Engine";

    std::unique_ptr<Window> m_Window = nullptr;
    std::unique_ptr<EngineDevice> m_Device = nullptr;
    std::unique_ptr<SwapChain> m_SwapChain = nullptr;
    std::unique_ptr<Pipeline> m_Pipeline = nullptr;

    std::vector<vk::raii::CommandBuffer> m_CommandBuffers;
    std::vector<vk::ImageLayout> m_SwapChainImageLayouts;
    std::vector<Vertex> m_MeshVertices;
    std::vector<uint32_t> m_MeshIndices;
    VkBuffer m_VertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory m_VertexBufferMemory = VK_NULL_HANDLE;
    VkBuffer m_IndexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory m_IndexBufferMemory = VK_NULL_HANDLE;

    // Semaforos que indican: "la imagen de swapchain ya esta disponible".
    std::vector<vk::raii::Semaphore> m_ImageAvailableSemaphores;

    // Semaforos que indican: "la GPU ya termino de renderizar esta imagen".
    // Van por imagen de swapchain para no reutilizar una imagen aun ocupada.
    std::vector<vk::raii::Semaphore> m_RenderFinishedSemaphores;

    // Fences para limitar cuantos frames puede preparar la CPU por delante.
    std::vector<vk::raii::Fence> m_InFlightFences;

    // Que frame/fence esta usando actualmente cada imagen de swapchain.
    std::vector<VkFence> m_ImagesInFlight;

    size_t m_CurrentFrame = 0;
};
