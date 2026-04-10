#pragma once

#include <array>
#include <cstddef>
#include <vulkan/vulkan_raii.hpp>

// Vertex describe el layout real de los datos que llegan desde un vertex buffer.
// En OpenGL esta informacion solia vivir en glVertexAttribPointer y en el VAO.
// En Vulkan se expresa de forma declarativa dentro de la pipeline.
struct Vertex
{
    float position[3];
    float color[3];

    static vk::VertexInputBindingDescription GetBindingDescription()
    {
        return vk::VertexInputBindingDescription{
            .binding = 0,
            .stride = sizeof(Vertex),
            .inputRate = vk::VertexInputRate::eVertex
        };
    }

    static std::array<vk::VertexInputAttributeDescription, 2> GetAttributeDescriptions()
    {
        return {
            vk::VertexInputAttributeDescription{
                .location = 0,
                .binding = 0,
                .format = vk::Format::eR32G32B32Sfloat,
                .offset = static_cast<uint32_t>(offsetof(Vertex, position))
            },
            vk::VertexInputAttributeDescription{
                .location = 1,
                .binding = 0,
                .format = vk::Format::eR32G32B32Sfloat,
                .offset = static_cast<uint32_t>(offsetof(Vertex, color))
            }
        };
    }
};
