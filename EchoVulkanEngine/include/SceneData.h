#pragma once

#include <glm/mat4x4.hpp>

struct PushConstantData
{
    glm::mat4 modelViewProjection{ 1.0f };
};
