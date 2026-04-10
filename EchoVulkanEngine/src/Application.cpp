#include "Application.h"
#include "GltfMeshLoader.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>

#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace
{
    MeshData CreateFallbackTriangle()
    {
        return MeshData{
            {
                Vertex{ { 0.0f, -0.5f, 0.0f }, { 1.0f, 0.0f, 0.0f } },
                Vertex{ { 0.5f, 0.5f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
                Vertex{ { -0.5f, 0.5f, 0.0f }, { 0.0f, 0.0f, 1.0f } }
            },
            { 0, 1, 2 }
        };
    }

    PushConstantData BuildPushConstants(VkExtent2D swapChainExtent)
    {
        const float aspectRatio =
            static_cast<float>(swapChainExtent.width) /
            static_cast<float>(swapChainExtent.height);

        glm::mat4 model = glm::rotate(glm::mat4(1.0f), glm::radians(-25.0f), glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::rotate(model, glm::radians(35.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        const glm::mat4 view = glm::lookAt(
            glm::vec3(0.0f, 0.0f, 2.6f),
            glm::vec3(0.0f, 0.0f, 0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f));

        glm::mat4 projection = glm::perspective(glm::radians(45.0f), aspectRatio, 0.1f, 10.0f);
        projection[1][1] *= -1.0f;

        PushConstantData pushConstants{};
        pushConstants.modelViewProjection = projection * view * model;
        return pushConstants;
    }
}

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

    LoadMeshData();
    CreateGeometryBuffers();

    m_SwapChainImageLayouts.assign(
        m_SwapChain->GetImageCount(),
        vk::ImageLayout::eUndefined);

    std::cout << "SwapChain creada correctamente." << std::endl;
    std::cout << "Numero de imagenes en swapchain: " << m_SwapChain->GetImageCount() << std::endl;
    std::cout << "Dynamic rendering configurado correctamente." << std::endl;
    std::cout << "Graphics Pipeline creada correctamente." << std::endl;
    std::cout << "Vertex/Index buffers creados correctamente." << std::endl;
}

void Application::LoadMeshData()
{
    try
    {
        const std::filesystem::path meshPath =
            GltfMeshLoader::ResolveAssetPath("Assets/Cube.glb");
        MeshData meshData = GltfMeshLoader::LoadFirstMesh(meshPath);

        m_MeshVertices = std::move(meshData.vertices);
        m_MeshIndices = std::move(meshData.indices);

        std::cout << "Mesh cargada desde: " << meshPath.string() << std::endl;
        std::cout << "Vertices importados: " << m_MeshVertices.size() << std::endl;
        std::cout << "Indices importados: " << m_MeshIndices.size() << std::endl;
    }
    catch (const std::exception& e)
    {
        std::cerr << "No se pudo cargar Cube.glb, usando triangulo fallback: "
                  << e.what() << std::endl;

        MeshData fallbackMesh = CreateFallbackTriangle();
        m_MeshVertices = std::move(fallbackMesh.vertices);
        m_MeshIndices = std::move(fallbackMesh.indices);
    }
}

void Application::CreateGeometryBuffers()
{
    CreateVertexBuffer();
    CreateIndexBuffer();
}

void Application::CreateVertexBuffer()
{
    // Sin vertices cargados no podemos crear el recurso GPU que luego
    // alimentara al vertex shader.
    if (m_MeshVertices.empty())
    {
        throw std::runtime_error("No hay vertices cargados para crear el vertex buffer.");
    }

    // Tamano total del array de vertices en bytes.
    // VkDeviceSize es el tipo Vulkan para tamaños de memoria/recursos.
    const VkDeviceSize bufferSize = sizeof(m_MeshVertices[0]) * m_MeshVertices.size();

    // stagingBuffer:
    // buffer temporal visible por CPU donde copiamos primero los datos.
    // Patron habitual en Vulkan:
    // CPU -> staging buffer -> buffer final en memoria local de GPU.
    VkBuffer stagingBuffer = VK_NULL_HANDLE;

    // Bloque de memoria asociado a ese staging buffer.
    // En Vulkan buffer y memoria se crean/enlazan por separado.
    VkDeviceMemory stagingBufferMemory = VK_NULL_HANDLE;

    // Creamos el staging buffer como origen de transferencia.
    //
    // VK_BUFFER_USAGE_TRANSFER_SRC_BIT:
    // este buffer actuara como fuente en una copia GPU.
    //
    // VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT:
    // la CPU podra mapear esta memoria y escribir en ella.
    //
    // VK_MEMORY_PROPERTY_HOST_COHERENT_BIT:
    // no hace falta flush manual tras escribir desde CPU.
    m_Device->createBuffer(
        bufferSize,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        stagingBuffer,
        stagingBufferMemory);

    // Puntero CPU que apuntara a la memoria mapeada.
    void* mappedData = nullptr;

    // Mapear memoria = pedir al driver una vista CPU de este bloque
    // para poder escribir bytes como si fuera memoria normal.
    vkMapMemory(m_Device->device(), stagingBufferMemory, 0, bufferSize, 0, &mappedData);

    // Copiamos los vertices desde RAM al staging buffer.
    // Aqui aun no se dibuja nada: solo se preparan los datos.
    std::memcpy(mappedData, m_MeshVertices.data(), static_cast<size_t>(bufferSize));

    // Cerramos el mapeo. Como la memoria es HOST_COHERENT, no necesitamos flush.
    vkUnmapMemory(m_Device->device(), stagingBufferMemory);

    // Creamos ahora el vertex buffer final, el que luego se enlazara con
    // bindVertexBuffers antes del draw.
    //
    // VK_BUFFER_USAGE_TRANSFER_DST_BIT:
    // sera el destino de la copia desde el staging buffer.
    //
    // VK_BUFFER_USAGE_VERTEX_BUFFER_BIT:
    // Vulkan sabra que este buffer se usara como fuente de atributos de vertice.
    //
    // VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT:
    // memoria optima para GPU. Suele no ser accesible por CPU, pero es la
    // mejor opcion para renderizar.
    m_Device->createBuffer(
        bufferSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        m_VertexBuffer,
        m_VertexBufferMemory);

    // Copia real en GPU:
    // los bytes pasan del staging buffer al vertex buffer final.
    m_Device->copyBuffer(stagingBuffer, m_VertexBuffer, bufferSize);

    // El staging buffer ya no hace falta despues de la copia, asi que
    // liberamos primero el objeto buffer...
    vkDestroyBuffer(m_Device->device(), stagingBuffer, nullptr);

    // ...y luego su memoria asociada.
    vkFreeMemory(m_Device->device(), stagingBufferMemory, nullptr);
}

void Application::CreateIndexBuffer()
{
    // Sin indices cargados no podemos crear el recurso que usara drawIndexed.
    if (m_MeshIndices.empty())
    {
        throw std::runtime_error("No hay indices cargados para crear el index buffer.");
    }

    // Tamano total del array de indices en bytes.
    const VkDeviceSize bufferSize = sizeof(m_MeshIndices[0]) * m_MeshIndices.size();

    // Buffer temporal visible por CPU para preparar los indices.
    VkBuffer stagingBuffer = VK_NULL_HANDLE;

    // Memoria asociada al staging buffer.
    VkDeviceMemory stagingBufferMemory = VK_NULL_HANDLE;

    // Igual que en el vertex buffer, primero escribimos los datos en
    // una memoria accesible por CPU y luego los copiamos al recurso final.
    m_Device->createBuffer(
        bufferSize,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        stagingBuffer,
        stagingBufferMemory);

    // Puntero CPU al bloque mapeado.
    void* mappedData = nullptr;

    // Abrimos un acceso CPU a esa memoria.
    vkMapMemory(m_Device->device(), stagingBufferMemory, 0, bufferSize, 0, &mappedData);

    // Copiamos el array de indices desde RAM.
    std::memcpy(mappedData, m_MeshIndices.data(), static_cast<size_t>(bufferSize));

    // Cerramos el mapeo al terminar de escribir.
    vkUnmapMemory(m_Device->device(), stagingBufferMemory);

    // Creamos el index buffer final en memoria optima para GPU.
    //
    // VK_BUFFER_USAGE_INDEX_BUFFER_BIT:
    // este buffer se enlazara con bindIndexBuffer.
    m_Device->createBuffer(
        bufferSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        m_IndexBuffer,
        m_IndexBufferMemory);

    // Transferimos los indices al recurso final que usara la GPU al dibujar.
    m_Device->copyBuffer(stagingBuffer, m_IndexBuffer, bufferSize);

    // Liberamos el staging buffer temporal...
    vkDestroyBuffer(m_Device->device(), stagingBuffer, nullptr);

    // ...y su memoria.
    vkFreeMemory(m_Device->device(), stagingBufferMemory, nullptr);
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
    // -------------------------------------------------------------------------
    // 1) COMENZAR LA GRABACIÓN DEL COMMAND BUFFER
    // -------------------------------------------------------------------------
    // Un command buffer en Vulkan es una "lista grabada" de órdenes para la GPU.
    // Aquí NO se ejecutan todavía los comandos.
    // Aquí simplemente los estamos registrando en memoria para luego enviarlos
    // a una cola (queue) con vkQueueSubmit.
    //
    // beginInfo vacío:
    // - No estamos usando flags especiales.
    // - No es un secondary command buffer.
    // - No estamos indicando herencia de render pass ni nada parecido.
    constexpr vk::CommandBufferBeginInfo beginInfo{};
    commandBuffer.begin(beginInfo);

    // -------------------------------------------------------------------------
    // 2) DEFINIR EL COLOR DE LIMPIEZA DEL ATTACHMENT DE COLOR
    // -------------------------------------------------------------------------
    // Esto se usará porque más abajo el color attachment tiene loadOp = eClear.
    // Es decir, al comenzar el rendering, la imagen se limpiará con este color.
    vk::ClearValue clearColor{};
    clearColor.color.float32[0] = 0.05f; // R
    clearColor.color.float32[1] = 0.05f; // G
    clearColor.color.float32[2] = 0.08f; // B
    clearColor.color.float32[3] = 1.0f;  // A

    // -------------------------------------------------------------------------
    // 3) OBTENER EL TAMAÑO DE LA SWAPCHAIN Y DEFINIR EL ÁREA DE RENDER
    // -------------------------------------------------------------------------
    // La swapchain tiene varias imágenes, todas normalmente del tamaño de la
    // ventana. Necesitamos ese tamaño para:
    // - renderArea
    // - viewport
    // - scissor
    const VkExtent2D swapChainExtent = m_SwapChain->GetSwapChainExtent();

    // renderArea define la región de la imagen sobre la que vamos a renderizar.
    // Aquí usamos toda la imagen: desde (0,0) hasta ancho/alto completo.
    const vk::Rect2D renderArea{
        .offset = { 0, 0 },
        .extent = { swapChainExtent.width, swapChainExtent.height }
    };

    // viewport transforma las coordenadas de clip psace /NDC (Normalized Device Coordinates), a coordenadas de pantalla (píxeles)
    // En la práctica le dice a Vulkan cómo mapear el resultado del vertex shader
    // sobre la imagen destino.
    // Modelo → Mundo → Vista → Proyección → Clip Space → NDC → Viewport → Pantalla
    // 
    //Ejemplo completo 2D
    //swapChainExtent = 1920x1080
    //    y un punto en NDC : (0.5, 0.0)
    //    Resultado en pantalla
    //    x = (0.5 + 1) * 0.5 * 1920 = 1440
    //    y = (0.0 + 1) * 0.5 * 1080 = 540

    // Ejemplo completo 3D
    // swapChainExtent = 1920x1080
    // FOV = 90°
    // aspect = 1920 / 1080 = 1.777...
    //
    // Punto en view space:
        //Pview = (1.0, 0.0, -2.0, 1.0)
        // Paso a clip space (simplificado para FOV 90°):
        //x_clip = 1.0 / aspect(1.777 = 0.5625)
        //y_clip = 0.0
        //w_clip = -(2.0)

        // Perspective divide:
        //x_ndc = 0.5625 / 2.0 = 0.28125
        //y_ndc = 0.0 / 2.0 = 0.0

        // Paso a pantalla:
        //x_screen = (0.28125 + 1) * 0.5 * 1920 = 1230
        //y_screen = (0.0 + 1) * 0.5 * 1080 = 540

        // Resultado final:
        //screen = (1230, 540)


    const vk::Viewport viewport{
        .x = 0.0f,
        .y = 0.0f,
        .width = static_cast<float>(swapChainExtent.width),
        .height = static_cast<float>(swapChainExtent.height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f
    };

    // La API permite pasar arrays de viewports y scissors.
    // Aquí usamos uno solo.
    const vk::Viewport viewports[] = {
        viewport
    };

    // El scissor recorta el área en la que realmente se puede escribir.
    // Aunque el viewport cubra todo, el scissor también debe permitir esa zona.
    // Aquí también usamos toda la pantalla.
    const vk::Rect2D scissors[] = {
        renderArea
    };

    // -------------------------------------------------------------------------
    // 4) ELEGIR LA IMAGEN DE LA SWAPCHAIN SOBRE LA QUE VAMOS A DIBUJAR ESTE FRAME
    // -------------------------------------------------------------------------
    // imageIndex viene de vkAcquireNextImageKHR.
    // Eso significa: "de todas las imágenes de la swapchain, en este frame te
    // toca renderizar sobre esta concreta".
    //
    // Cada imagen de la swapchain tiene normalmente su VkImageView asociado.
    // El attachment de color del frame será esa imageView.
    const vk::ImageView attachmentImageView = *m_SwapChain->GetImageViews()[imageIndex];

    //Frame 1:
    //    CPU → Imagen0
    //    GPU →(vacío)

    //Frame 2 :
    //    CPU → Imagen1
    //    GPU → Imagen0

    // Frame 3 :
    //    CPU → Imagen2
    //    GPU → Imagen1

    //Frame 4 :
    //    CPU → Imagen0
    //    GPU → Imagen2
    //    Pantalla → Imagen0(frame antiguo)

    // -------------------------------------------------------------------------
    // 5) TRANSICIÓN DE LAYOUT DE LA IMAGEN DE SWAPCHAIN
    // -------------------------------------------------------------------------
    // Las imágenes en Vulkan no se usan "sin más". Hay que indicar en qué layout
    // están y a qué layout van a pasar según el uso que les vamos a dar.
    //
    // Aquí la imagen de swapchain pasa desde su layout anterior
    // m_SwapChainImageLayouts[imageIndex] a eColorAttachmentOptimal
    //
    // ¿Por qué?
    // Porque ahora la vamos a usar como attachment de color, es decir, como
    // destino de escritura del render.
    //
    // También se indican:
    // - access masks: qué tipo de acceso había antes y cuál habrá después
    // - pipeline stages: en qué etapas sincronizar la transición
    TransitionSwapChainImageLayout(
        commandBuffer,
        imageIndex,
        m_SwapChainImageLayouts[imageIndex],
        vk::ImageLayout::eColorAttachmentOptimal,
        {},
        vk::AccessFlagBits::eColorAttachmentWrite,
        vk::PipelineStageFlagBits::eTopOfPipe,
        vk::PipelineStageFlagBits::eColorAttachmentOutput);

    // -------------------------------------------------------------------------
    // 6) DESCRIBIR EL ATTACHMENT DE COLOR PARA DYNAMIC RENDERING
    // -------------------------------------------------------------------------
    // Esto le dice a Vulkan:
    // - qué image view vamos a usar como color attachment
    // - en qué layout estará durante el rendering
    // - qué hacer al comenzar (loadOp)
    // - qué hacer al terminar (storeOp)
    //
    // loadOp = eClear:
    //   limpia la imagen al entrar al rendering usando clearColor
    //
    // storeOp = eStore:
    //   conserva el resultado renderizado al terminar, porque luego queremos
    //   presentar esa imagen en pantalla.
    const vk::RenderingAttachmentInfo colorAttachmentInfo{
        .imageView = attachmentImageView,
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eStore,
        .clearValue = clearColor
    };

    // -------------------------------------------------------------------------
    // 7) DEFINIR EL CLEAR DEL DEPTH BUFFER
    // -------------------------------------------------------------------------
    // Un depth de 1.0f significa "lo más lejano posible".
    // Como lo normal es usar un test depth tipo Less/LessOrEqual, limpiar a 1.0
    // deja el depth listo para que cualquier geometría válida pueda escribir.
    vk::ClearValue depthClearValue{};
    depthClearValue.depthStencil = {
        1.0f,
        0
    };

    // -------------------------------------------------------------------------
    // 8) DESCRIBIR EL ATTACHMENT DE PROFUNDIDAD
    // -------------------------------------------------------------------------
    // Este attachment NO pertenece a la swapchain. Es una imagen depth creada
    // por tu engine para hacer depth testing durante el render.
    //
    // imageLayout = eDepthStencilAttachmentOptimal:
    //   layout óptimo para usarla como depth attachment
    //
    // loadOp = eClear:
    //   la limpiamos al inicio del pass
    //
    // storeOp = eDontCare:
    //   al terminar no nos importa conservar el contenido del depth
    //   (en este ejemplo)
    const vk::RenderingAttachmentInfo depthAttachmentInfo{
        .imageView = m_SwapChain->GetDepthImageView(),
        .imageLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eDontCare,
        .clearValue = depthClearValue
    };

    // -------------------------------------------------------------------------
    // 9) DEFINIR EL BLOQUE DE DYNAMIC RENDERING
    // -------------------------------------------------------------------------
    // renderingInfo describe la operación de rendering actual:
    // - sobre qué área se renderiza
    // - cuántas capas hay (1 = render normal 2D/3D no array)
    // - qué attachments de color hay
    // - qué attachment de depth hay
    //
    // En el modelo moderno de Vulkan esto sustituye al viejo RenderPass +
    // Framebuffer persistentes.
    const vk::RenderingInfo renderingInfo{
        .renderArea = renderArea,
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachmentInfo,
        .pDepthAttachment = &depthAttachmentInfo
    };

    // -------------------------------------------------------------------------
    // 10) CONFIGURAR ESTADOS DINÁMICOS
    // -------------------------------------------------------------------------
    // Estos comandos indican a la GPU:
    // - qué viewport usar
    // - qué scissor usar
    //
    // Esto solo funciona si el pipeline fue creado con esos estados como
    // dinámicos.
    commandBuffer.setViewport(0, viewports);
    commandBuffer.setScissor(0, scissors);

    // -------------------------------------------------------------------------
    // 11) COMENZAR EL BLOQUE DE RENDERING
    // -------------------------------------------------------------------------
    // Desde aquí, los draws que grabemos usarán los attachments definidos arriba.
    // Es como decir:
    // "A partir de ahora voy a dibujar sobre esta imagen de color y este depth".
    commandBuffer.beginRendering(renderingInfo);

    // -------------------------------------------------------------------------
    // 12) BIND DEL GRAPHICS PIPELINE
    // -------------------------------------------------------------------------
    // El pipeline encapsula gran parte del estado fijo del render:
    // - vertex shader
    // - fragment shader
    // - rasterización
    // - blend
    // - depth test
    // - formato de attachments esperados
    //
    // Sin bindPipeline, drawIndexed no sabría con qué pipeline dibujar.
    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_Pipeline->GetPipeline());

    // -------------------------------------------------------------------------
    // 13) PREPARAR LOS VERTEX BUFFERS
    // -------------------------------------------------------------------------
    // En Vulkan no existe un VAO como en OpenGL.
    // Aquí ligas explícitamente qué buffer contiene los vértices.
    const vk::Buffer vertexBuffers[] = {
        m_VertexBuffer
    };

    // offset = 0 significa empezar a leer vértices desde el inicio del buffer.
    const VkDeviceSize offsets[] = {
        0
    };

    // -------------------------------------------------------------------------
    // 14) BIND DEL VERTEX BUFFER E INDEX BUFFER
    // -------------------------------------------------------------------------
    // bindVertexBuffers:
    //   asocia el buffer de vértices al binding slot 0
    //
    // bindIndexBuffer:
    //   asocia el buffer de índices, indicando que sus índices son uint32_t
    //
    // Gracias a esto drawIndexed sabrá:
    // - de dónde leer los vértices
    // - qué orden de índices usar
    commandBuffer.bindVertexBuffers(0, vertexBuffers, offsets);
    commandBuffer.bindIndexBuffer(m_IndexBuffer, 0, vk::IndexType::eUint32);

    // -------------------------------------------------------------------------
    // 15) CONSTRUIR Y ENVIAR PUSH CONSTANTS
    // -------------------------------------------------------------------------
    // Las push constants son una forma muy rápida de mandar un bloque pequeño de
    // datos al shader sin crear uniform buffers ni descriptor sets.
    //
    // Aquí probablemente estás mandando alguna matriz o datos derivados del
    // tamaño del swapchain.
    const PushConstantData pushConstants = BuildPushConstants(swapChainExtent);

    // Se envían:
    // - al pipeline layout correspondiente
    // - al shader stage indicado (vertex)
    // - con offset 0
    commandBuffer.pushConstants<PushConstantData>(
        m_Pipeline->GetVkPipelineLayout(),
        vk::ShaderStageFlagBits::eVertex,
        0,
        pushConstants);

    // -------------------------------------------------------------------------
    // 16) GRABAR EL DRAW
    // -------------------------------------------------------------------------
    // drawIndexed NO dibuja ahora mismo.
    // Solo graba la orden de dibujado dentro del command buffer.
    //
    // Parámetros:
    // - indexCount: número de índices a consumir
    // - instanceCount: 1 (no hay instancing)
    // - firstIndex: 0
    // - vertexOffset: 0
    // - firstInstance: 0
    commandBuffer.drawIndexed(static_cast<uint32_t>(m_MeshIndices.size()), 1, 0, 0, 0);

    // -------------------------------------------------------------------------
    // 17) TERMINAR EL BLOQUE DE RENDERING
    // -------------------------------------------------------------------------
    // A partir de aquí ya no se pueden emitir draws para esos attachments dentro
    // de este bloque beginRendering/endRendering.
    commandBuffer.endRendering();

    // -------------------------------------------------------------------------
    // 18) TRANSICIÓN FINAL DE LA IMAGEN DE SWAPCHAIN A PRESENTACIÓN
    // -------------------------------------------------------------------------
    // La imagen ya ha sido usada como color attachment.
    // Ahora queremos entregársela al sistema de presentación para mostrarla en
    // pantalla.
    //
    // Por eso la pasamos de:
    //   eColorAttachmentOptimal
    // a:
    //   ePresentSrcKHR
    //
    // Ese layout es el esperado por el present engine.
    TransitionSwapChainImageLayout(
        commandBuffer,
        imageIndex,
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::ImageLayout::ePresentSrcKHR,
        vk::AccessFlagBits::eColorAttachmentWrite,
        {},
        vk::PipelineStageFlagBits::eColorAttachmentOutput,
        vk::PipelineStageFlagBits::eBottomOfPipe);

    // -------------------------------------------------------------------------
    // 19) TERMINAR LA GRABACIÓN DEL COMMAND BUFFER
    // -------------------------------------------------------------------------
    // Ahora el command buffer ya contiene toda la secuencia de órdenes GPU para
    // este frame:
    // - transición de imagen
    // - clear
    // - begin rendering
    // - bind pipeline
    // - bind buffers
    // - push constants
    // - drawIndexed
    // - end rendering
    // - transición a present
    //
    // Después de esto normalmente lo enviarás a la graphics queue con submit.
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

void Application::DestroyGeometryBuffers()
{
    if (m_IndexBuffer != VK_NULL_HANDLE)
    {
        vkDestroyBuffer(m_Device->device(), m_IndexBuffer, nullptr);
        m_IndexBuffer = VK_NULL_HANDLE;
    }

    if (m_IndexBufferMemory != VK_NULL_HANDLE)
    {
        vkFreeMemory(m_Device->device(), m_IndexBufferMemory, nullptr);
        m_IndexBufferMemory = VK_NULL_HANDLE;
    }

    if (m_VertexBuffer != VK_NULL_HANDLE)
    {
        vkDestroyBuffer(m_Device->device(), m_VertexBuffer, nullptr);
        m_VertexBuffer = VK_NULL_HANDLE;
    }

    if (m_VertexBufferMemory != VK_NULL_HANDLE)
    {
        vkFreeMemory(m_Device->device(), m_VertexBufferMemory, nullptr);
        m_VertexBufferMemory = VK_NULL_HANDLE;
    }

    m_MeshVertices.clear();
    m_MeshIndices.clear();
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
    DestroyGeometryBuffers();

    m_Pipeline.reset();
    m_SwapChain.reset();
    m_Device.reset();
    m_Window.reset();

    std::cout << "Recursos liberados correctamente." << std::endl;
}
