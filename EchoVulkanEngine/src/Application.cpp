#include "Application.h"

#include <iostream>
#include <memory>
#include <stdexcept>

Application::Application() = default;
Application::~Application() = default;

void Application::Run()
{
    Init();
    MainLoop();
    Cleanup();
}

void Application::Init()
{
    InitWindow();
    InitVulkan();
}

void Application::InitWindow()
{
    m_Window = std::make_unique<Window>(
        static_cast<int>(WINDOW_WIDTH),
        static_cast<int>(WINDOW_HEIGHT),
        WINDOW_TITLE
    );

    std::cout << "Ventana creada correctamente." << std::endl;
}

void Application::InitVulkan()
{
    m_Device = std::make_unique<EngineDevice>(*m_Window);

    CreateRenderResources();
    CreateCommandBuffers();
    CreateSyncObjects();

    std::cout << "Contexto Vulkan creado correctamente." << std::endl;
    std::cout << "CommandBuffers creados correctamente." << std::endl;
    std::cout << "SyncObjects creados correctamente." << std::endl;
}

void Application::CreateRenderResources()
{
    VkExtent2D initialExtent{
        WINDOW_WIDTH,
        WINDOW_HEIGHT
    };

    // La swapchain depende de surface + device + queues.
    m_SwapChain = std::make_unique<SwapChain>(*m_Device, initialExtent);

    // El shader Slang compila a un unico modulo SPIR-V con dos entry points:
    // uno de vertex y otro de fragment.
    m_Pipeline = std::make_unique<Pipeline>(
        *m_Device,
        *m_SwapChain,
        "shaders/09_shader_base.spv",
        "vertMain",
        "fragMain"
    );
    m_SwapChainImageLayouts.assign(
        m_SwapChain->GetImageCount(),
        vk::ImageLayout::eUndefined);

    std::cout << "SwapChain creada correctamente." << std::endl;
    std::cout << "Numero de imagenes en swapchain: " << m_SwapChain->GetImageCount() << std::endl;
    std::cout << "Dynamic rendering configurado correctamente." << std::endl;
    std::cout << "Graphics Pipeline creado correctamente." << std::endl;
}

void Application::CreateCommandBuffers()
{
    vk::CommandBufferAllocateInfo allocInfo{
        .commandPool = *m_Device->GetCommandPoolRaii(),
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = static_cast<uint32_t>(m_SwapChain->GetImageCount())
    };

    m_CommandBuffers = m_Device->GetDevice().allocateCommandBuffers(allocInfo);
}

void Application::RecordCommandBuffer(const vk::raii::CommandBuffer& commandBuffer, uint32_t imageIndex)
{
    constexpr vk::CommandBufferBeginInfo beginInfo{};
    commandBuffer.begin(beginInfo);

    vk::ClearValue clearColor{};
    clearColor.color.float32[0] = 0.05f;
    clearColor.color.float32[1] = 0.05f;
    clearColor.color.float32[2] = 0.08f;
    clearColor.color.float32[3] = 1.0f;

    const VkExtent2D swapChainExtent = m_SwapChain->GetSwapChainExtent();
    const vk::Rect2D renderArea{
        .offset = { 0, 0 },
        .extent = { swapChainExtent.width, swapChainExtent.height }
    };
    const vk::Viewport viewport{
        .x = 0.0f,
        .y = 0.0f,
        .width = static_cast<float>(swapChainExtent.width),
        .height = static_cast<float>(swapChainExtent.height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f
    };
    const vk::Viewport viewports[] = {
        viewport
    };
    const vk::Rect2D scissors[] = {
        renderArea
    };
    // Cada frame se renderiza sobre una imagen concreta de la swapchain.
    const vk::ImageView attachmentImageView = *m_SwapChain->GetImageViews()[imageIndex];

    TransitionSwapChainImageLayout(
        commandBuffer,
        imageIndex,
        m_SwapChainImageLayouts[imageIndex],
        vk::ImageLayout::eColorAttachmentOptimal,
        {},
        vk::AccessFlagBits::eColorAttachmentWrite,
        vk::PipelineStageFlagBits::eTopOfPipe,
        vk::PipelineStageFlagBits::eColorAttachmentOutput);

    const vk::RenderingAttachmentInfo colorAttachmentInfo{
        .imageView = attachmentImageView,
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eStore,
        .clearValue = clearColor
    };
    const vk::RenderingInfo renderingInfo{
        .renderArea = renderArea,
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachmentInfo
    };

    // En dynamic rendering el attachment se describe directamente en el
    // command buffer, sin pasar por RenderPass ni Framebuffer persistentes.
    commandBuffer.setViewport(0, viewports);
    commandBuffer.setScissor(0, scissors);
    commandBuffer.beginRendering(renderingInfo);
    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_Pipeline->GetPipeline());

    // Dibujamos 3 vertices. No hay vertex buffer: el vertex shader genera las
    // posiciones usando gl_VertexIndex.
    commandBuffer.draw(3, 1, 0, 0);
    commandBuffer.endRendering();

    TransitionSwapChainImageLayout(
        commandBuffer,
        imageIndex,
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::ImageLayout::ePresentSrcKHR,
        vk::AccessFlagBits::eColorAttachmentWrite,
        {},
        vk::PipelineStageFlagBits::eColorAttachmentOutput,
        vk::PipelineStageFlagBits::eBottomOfPipe);

    commandBuffer.end();
}

void Application::TransitionSwapChainImageLayout(
    const vk::raii::CommandBuffer& commandBuffer,
    uint32_t imageIndex,
    vk::ImageLayout oldLayout,
    vk::ImageLayout newLayout,
    vk::AccessFlags srcAccessMask,
    vk::AccessFlags dstAccessMask,
    vk::PipelineStageFlags srcStageMask,
    vk::PipelineStageFlags dstStageMask)
{
    // Las imagenes de swapchain no "cambian de uso" solas. Esta barrera
    // deja claro para la GPU como se venian usando y como se usaran despues.
    const vk::ImageMemoryBarrier barrier{
        .srcAccessMask = srcAccessMask,
        .dstAccessMask = dstAccessMask,
        .oldLayout = oldLayout,
        .newLayout = newLayout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = m_SwapChain->GetImage(imageIndex),
        .subresourceRange = {
            .aspectMask = vk::ImageAspectFlagBits::eColor,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        }
    };
    const vk::ImageMemoryBarrier barriers[] = {
        barrier
    };

    commandBuffer.pipelineBarrier(
        srcStageMask,
        dstStageMask,
        {},
        nullptr,
        nullptr,
        barriers);

    m_SwapChainImageLayouts[imageIndex] = newLayout;
}

void Application::CreateSyncObjects()
{
    m_ImageAvailableSemaphores.clear();
    m_InFlightFences.clear();
    m_RenderFinishedSemaphores.clear();

    m_ImageAvailableSemaphores.reserve(MAX_FRAMES_IN_FLIGHT);
    m_InFlightFences.reserve(MAX_FRAMES_IN_FLIGHT);

    // Importante: renderFinished va por imagen de swapchain.
    m_RenderFinishedSemaphores.reserve(m_SwapChain->GetImageCount());

    constexpr vk::SemaphoreCreateInfo semaphoreInfo{};
    constexpr vk::FenceCreateInfo fenceInfo{
        .flags = vk::FenceCreateFlagBits::eSignaled
    };

    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
    {
        // imageAvailable: la imagen ya puede renderizarse
        m_ImageAvailableSemaphores.emplace_back(m_Device->GetDevice(), semaphoreInfo);

        // inFlightFence: la GPU ya termino con este slot de frame
        m_InFlightFences.emplace_back(m_Device->GetDevice(), fenceInfo);
    }

    for (size_t i = 0; i < m_SwapChain->GetImageCount(); i++)
    {
        // renderFinished: esta imagen ya se puede presentar
        m_RenderFinishedSemaphores.emplace_back(m_Device->GetDevice(), semaphoreInfo);
    }

    m_ImagesInFlight.resize(m_SwapChain->GetImageCount(), VK_NULL_HANDLE);
}

void Application::DestroySyncObjects()
{
    m_ImageAvailableSemaphores.clear();
    m_RenderFinishedSemaphores.clear();
    m_InFlightFences.clear();
    m_ImagesInFlight.clear();
    m_SwapChainImageLayouts.clear();
}

void Application::DestroyCommandBuffers()
{
    m_CommandBuffers.clear();
}

void Application::WaitForCurrentFrame()
{
    const vk::Result waitResult = m_Device->GetDevice().waitForFences(
        { *m_InFlightFences[m_CurrentFrame] },
        VK_TRUE,
        UINT64_MAX);

    if (waitResult != vk::Result::eSuccess)
    {
        throw std::runtime_error("failed to wait for current frame fence!");
    }
}

bool Application::AcquireNextSwapChainImage(uint32_t& imageIndex)
{
    try
    {
        const auto acquireResult = m_SwapChain->GetSwapChain().acquireNextImage(
            UINT64_MAX,
            *m_ImageAvailableSemaphores[m_CurrentFrame]);

        imageIndex = acquireResult.value;

        if (acquireResult.result != vk::Result::eSuccess &&
            acquireResult.result != vk::Result::eSuboptimalKHR)
        {
            throw std::runtime_error("failed to acquire swap chain image!");
        }

        return true;
    }
    catch (const vk::OutOfDateKHRError&)
    {
        return false;
    }
}

void Application::WaitForImageInFlight(uint32_t imageIndex)
{
    if (m_ImagesInFlight[imageIndex] == VK_NULL_HANDLE)
    {
        return;
    }

    const vk::Result waitResult = m_Device->GetDevice().waitForFences(
        { m_ImagesInFlight[imageIndex] },
        VK_TRUE,
        UINT64_MAX);

    if (waitResult != vk::Result::eSuccess)
    {
        throw std::runtime_error("failed to wait for image in flight!");
    }
}

void Application::RecordCommandBufferForImage(uint32_t imageIndex)
{
    // Regrabamos cada frame porque el attachment y su layout dependen
    // de la imagen de swapchain adquirida.
    m_CommandBuffers[imageIndex].reset();
    RecordCommandBuffer(m_CommandBuffers[imageIndex], imageIndex);
}

void Application::SubmitCommandBuffer(uint32_t imageIndex)
{
    // Asociamos esta imagen al fence del frame actual para no reutilizarla
    // mientras siga teniendo trabajo pendiente en GPU.
    m_ImagesInFlight[imageIndex] = *m_InFlightFences[m_CurrentFrame];
    m_Device->GetDevice().resetFences({ *m_InFlightFences[m_CurrentFrame] });

    const vk::Semaphore waitSemaphore = *m_ImageAvailableSemaphores[m_CurrentFrame];
    const vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
    const vk::Semaphore signalSemaphore = *m_RenderFinishedSemaphores[imageIndex];
    const vk::CommandBuffer rawCommandBuffer = *m_CommandBuffers[imageIndex];

    const vk::SubmitInfo submitInfo{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &waitSemaphore,
        .pWaitDstStageMask = &waitStage,
        .commandBufferCount = 1,
        .pCommandBuffers = &rawCommandBuffer,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &signalSemaphore
    };

    m_Device->GetGraphicsQueue().submit(submitInfo, *m_InFlightFences[m_CurrentFrame]);
}

bool Application::PresentImage(uint32_t imageIndex)
{
    const vk::Semaphore signalSemaphore = *m_RenderFinishedSemaphores[imageIndex];
    const vk::SwapchainKHR swapChain = *m_SwapChain->GetSwapChain();
    const vk::PresentInfoKHR presentInfo{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &signalSemaphore,
        .swapchainCount = 1,
        .pSwapchains = &swapChain,
        .pImageIndices = &imageIndex
    };

    const vk::Result result = m_Device->GetPresentQueue().presentKHR(presentInfo);

    if (result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR)
    {
        return false;
    }

    if (result != vk::Result::eSuccess)
    {
        throw std::runtime_error("failed to present swap chain image!");
    }

    return true;
}

void Application::DrawFrame()
{
    // 1. Esperar a que el slot CPU/GPU de este frame quede libre.
    WaitForCurrentFrame();

    uint32_t imageIndex = 0;

    // 2. Pedir a la swapchain una imagen disponible para renderizar.
    if (!AcquireNextSwapChainImage(imageIndex))
    {
        return;
    }

    // 3. Si esa imagen seguia en uso por un frame anterior, esperamos.
    WaitForImageInFlight(imageIndex);

    // 4. Grabar trabajo GPU para esa imagen concreta.
    RecordCommandBufferForImage(imageIndex);

    // 5. Enviar el command buffer a la cola grafica.
    SubmitCommandBuffer(imageIndex);

    // 6. Pedir al sistema que presente cuando el render termine.
    PresentImage(imageIndex);

    m_CurrentFrame = (m_CurrentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void Application::MainLoop()
{
    while (!m_Window->ShouldClose())
    {
        m_Window->PollEvents();
        DrawFrame();
    }

    m_Device->GetDevice().waitIdle();
}

void Application::Cleanup()
{
    DestroySyncObjects();
    DestroyCommandBuffers();

    m_Pipeline.reset();
    m_SwapChain.reset();
    m_Device.reset();
    m_Window.reset();

    std::cout << "Recursos liberados correctamente." << std::endl;
}
