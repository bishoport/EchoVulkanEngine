#include "Pipeline.h"

#include <fstream>
#include <stdexcept>

namespace
{
    vk::PipelineShaderStageCreateInfo CreateShaderStageInfo(
        vk::ShaderStageFlagBits stage,
        vk::ShaderModule shaderModule,
        const char* entryPoint)
    {
        return vk::PipelineShaderStageCreateInfo{
            .stage = stage,
            .module = shaderModule,
            .pName = entryPoint
        };
    }

    vk::PipelineVertexInputStateCreateInfo CreateVertexInputState(
        const vk::VertexInputBindingDescription& bindingDescription,
        const std::array<vk::VertexInputAttributeDescription, 2>& attributeDescriptions)
    {
        return vk::PipelineVertexInputStateCreateInfo{
            .vertexBindingDescriptionCount = 1,
            .pVertexBindingDescriptions = &bindingDescription,
            .vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
            .pVertexAttributeDescriptions = attributeDescriptions.data()
        };
    }

    vk::PipelineInputAssemblyStateCreateInfo CreateTriangleInputAssemblyState()
    {
        return vk::PipelineInputAssemblyStateCreateInfo{
            .topology = vk::PrimitiveTopology::eTriangleList,
            .primitiveRestartEnable = VK_FALSE
        };
    }

    vk::PipelineRasterizationStateCreateInfo CreateRasterizationState()
    {
        return vk::PipelineRasterizationStateCreateInfo{
            .depthClampEnable = VK_FALSE,
            .rasterizerDiscardEnable = VK_FALSE,
            .polygonMode = vk::PolygonMode::eFill,
            .cullMode = vk::CullModeFlagBits::eBack,
            .frontFace = vk::FrontFace::eClockwise,
            .depthBiasEnable = VK_FALSE,
            .lineWidth = 1.0f
        };
    }

    vk::PipelineMultisampleStateCreateInfo CreateMultisampleState()
    {
        return vk::PipelineMultisampleStateCreateInfo{
            .rasterizationSamples = vk::SampleCountFlagBits::e1,
            .sampleShadingEnable = VK_FALSE
        };
    }

    vk::PipelineDepthStencilStateCreateInfo CreateDepthStencilState()
    {
        return vk::PipelineDepthStencilStateCreateInfo{
            .depthTestEnable = VK_TRUE,
            .depthWriteEnable = VK_TRUE,
            .depthCompareOp = vk::CompareOp::eLess,
            .depthBoundsTestEnable = VK_FALSE,
            .stencilTestEnable = VK_FALSE
        };
    }

    vk::PipelineColorBlendAttachmentState CreateColorBlendAttachmentState()
    {
        return vk::PipelineColorBlendAttachmentState{
            .blendEnable = VK_FALSE,
            .colorWriteMask =
                vk::ColorComponentFlagBits::eR |
                vk::ColorComponentFlagBits::eG |
                vk::ColorComponentFlagBits::eB |
                vk::ColorComponentFlagBits::eA
        };
    }

    vk::PipelineColorBlendStateCreateInfo CreateColorBlendState(
        const vk::PipelineColorBlendAttachmentState& colorBlendAttachment)
    {
        vk::PipelineColorBlendStateCreateInfo colorBlending{
            .logicOpEnable = VK_FALSE,
            .logicOp = vk::LogicOp::eCopy,
            .attachmentCount = 1,
            .pAttachments = &colorBlendAttachment
        };
        colorBlending.blendConstants[0] = 0.0f;
        colorBlending.blendConstants[1] = 0.0f;
        colorBlending.blendConstants[2] = 0.0f;
        colorBlending.blendConstants[3] = 0.0f;
        return colorBlending;
    }
}






Pipeline::Pipeline(
    EngineDevice& device,
    SwapChain& swapChain,
    const std::string& shaderModulePath,
    const std::string& vertEntryPoint,
    const std::string& fragEntryPoint)
    : m_Device(device), m_SwapChain(swapChain)
{
    CreatePipelineLayout();
    CreateGraphicsPipeline(shaderModulePath, vertEntryPoint, fragEntryPoint);
}

std::vector<char> Pipeline::ReadFile(const std::string& filepath)
{
    // Leemos el SPIR-V completo a memoria para crear despues el ShaderModule.
    std::ifstream file(filepath, std::ios::ate | std::ios::binary);

    if (!file.is_open())
    {
        throw std::runtime_error("failed to open file: " + filepath);
    }

    size_t fileSize = static_cast<size_t>(file.tellg());
    std::vector<char> buffer(fileSize);

    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();

    return buffer;
}

vk::raii::ShaderModule Pipeline::CreateShaderModule(const std::vector<char>& code)
{
    const vk::ShaderModuleCreateInfo createInfo{
        .codeSize = code.size(),
        .pCode = reinterpret_cast<const uint32_t*>(code.data())
    };

    return vk::raii::ShaderModule(m_Device.GetDevice(), createInfo);
}

void Pipeline::CreatePipelineLayout()
{
    const vk::PushConstantRange pushConstantRange{
        .stageFlags = vk::ShaderStageFlagBits::eVertex,
        .offset = 0,
        .size = sizeof(PushConstantData)
    };

    const vk::PipelineLayoutCreateInfo pipelineLayoutInfo{
        .setLayoutCount = 0,
        .pSetLayouts = nullptr,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &pushConstantRange
    };

    pipelineLayout = vk::raii::PipelineLayout(m_Device.GetDevice(), pipelineLayoutInfo);
}

void Pipeline::CreateGraphicsPipeline(
    const std::string& shaderModulePath,
    const std::string& vertEntryPoint,
    const std::string& fragEntryPoint)
{
    // En la ruta Slang cargamos un unico modulo SPIR-V y cada etapa
    // entra por un entry point distinto dentro del mismo shader module.
    auto shaderCode = ReadFile(shaderModulePath);
    vk::raii::ShaderModule shaderModule = CreateShaderModule(shaderCode);

    vk::PipelineShaderStageCreateInfo vertShaderStageInfo =
        CreateShaderStageInfo(vk::ShaderStageFlagBits::eVertex, *shaderModule, vertEntryPoint.c_str());
    vk::PipelineShaderStageCreateInfo fragShaderStageInfo =
        CreateShaderStageInfo(vk::ShaderStageFlagBits::eFragment, *shaderModule, fragEntryPoint.c_str());

    vk::PipelineShaderStageCreateInfo shaderStages[] = {
        vertShaderStageInfo,
        fragShaderStageInfo
    };

    // La pipeline conoce ahora el layout del vertex buffer: posicion + color.
    const vk::VertexInputBindingDescription bindingDescription = Vertex::GetBindingDescription();
    const auto attributeDescriptions = Vertex::GetAttributeDescriptions();
    vk::PipelineVertexInputStateCreateInfo vertexInputInfo =
        CreateVertexInputState(bindingDescription, attributeDescriptions);
    vk::PipelineInputAssemblyStateCreateInfo inputAssembly = CreateTriangleInputAssemblyState();

    const vk::PipelineViewportStateCreateInfo viewportState{
        .viewportCount = 1,
        .pViewports = nullptr,
        .scissorCount = 1,
        .pScissors = nullptr
    };

    // Viewport y scissor no quedan fijados aqui; se establecen luego
    // durante la grabacion del command buffer.
    // Equivalente mental con OpenGL:
    // - rasterizer: estado de rasterizacion
    // - multisampling: MSAA
    // - colorBlending: mezcla del color final en el attachment
    vk::PipelineRasterizationStateCreateInfo rasterizer = CreateRasterizationState();
    vk::PipelineMultisampleStateCreateInfo multisampling = CreateMultisampleState();
    vk::PipelineDepthStencilStateCreateInfo depthStencilState = CreateDepthStencilState();
    vk::PipelineColorBlendAttachmentState colorBlendAttachment = CreateColorBlendAttachmentState();
    vk::PipelineColorBlendStateCreateInfo colorBlending = CreateColorBlendState(colorBlendAttachment);
    const vk::DynamicState dynamicStates[] = {
        vk::DynamicState::eViewport,
        vk::DynamicState::eScissor
    };
    const vk::PipelineDynamicStateCreateInfo dynamicState{
        .dynamicStateCount = static_cast<uint32_t>(sizeof(dynamicStates) / sizeof(dynamicStates[0])),
        .pDynamicStates = dynamicStates
    };
    const vk::Format colorAttachmentFormat = static_cast<vk::Format>(m_SwapChain.GetSwapChainImageFormat());
    const vk::Format depthAttachmentFormat = static_cast<vk::Format>(m_SwapChain.GetDepthFormat());
    const vk::PipelineRenderingCreateInfo renderingInfo{
        // Dynamic rendering necesita saber de antemano el formato del
        // attachment de color, aunque ya no exista un RenderPass clasico.
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &colorAttachmentFormat,
        .depthAttachmentFormat = depthAttachmentFormat
    };

    const vk::GraphicsPipelineCreateInfo pipelineInfo{
        .pNext = &renderingInfo,
        .stageCount = 2,
        .pStages = shaderStages,
        .pVertexInputState = &vertexInputInfo,
        .pInputAssemblyState = &inputAssembly,
        .pViewportState = &viewportState,
        .pRasterizationState = &rasterizer,
        .pMultisampleState = &multisampling,
        .pDepthStencilState = &depthStencilState,
        .pColorBlendState = &colorBlending,
        .pDynamicState = &dynamicState,
        .layout = *pipelineLayout,
        .renderPass = nullptr,
        .subpass = 0,
        .basePipelineHandle = nullptr,
        .basePipelineIndex = -1
    };

    graphicsPipeline = vk::raii::Pipeline(m_Device.GetDevice(), nullptr, pipelineInfo);
}
