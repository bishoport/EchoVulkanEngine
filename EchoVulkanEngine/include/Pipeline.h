#pragma once

#include "engine_device.h"
#include "SceneData.h"
#include "SwapChain.h"
#include "Vertex.h"

#include <string>
#include <vector>

class Pipeline
{
public:
    Pipeline(
        EngineDevice& device,
        SwapChain& swapChain,
        const std::string& shaderModulePath,
        const std::string& vertEntryPoint = "main",
        const std::string& fragEntryPoint = "main");

    ~Pipeline() = default;

    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;
    Pipeline(Pipeline&&) = delete;
    Pipeline& operator=(Pipeline&&) = delete;

    const vk::raii::Pipeline& GetPipeline() const { return graphicsPipeline; }
    VkPipeline GetVkPipeline() const { return static_cast<VkPipeline>(*graphicsPipeline); }
    VkPipelineLayout GetVkPipelineLayout() const { return static_cast<VkPipelineLayout>(*pipelineLayout); }

private:
    static std::vector<char> ReadFile(const std::string& filepath);

    void CreateGraphicsPipeline(
        const std::string& shaderModulePath,
        const std::string& vertEntryPoint,
        const std::string& fragEntryPoint);

    vk::raii::ShaderModule CreateShaderModule(const std::vector<char>& code);
    void CreatePipelineLayout();

private:
    EngineDevice& m_Device;
    SwapChain& m_SwapChain;

    vk::raii::PipelineLayout pipelineLayout{ nullptr };
    vk::raii::Pipeline graphicsPipeline{ nullptr };
};
