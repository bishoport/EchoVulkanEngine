#pragma once

#include <vulkan/vulkan_raii.hpp>
#include <GLFW/glfw3.h>

#include <string>

// ============================================================
// Window.h
// Encapsula la ventana GLFW y expone lo necesario para Vulkan.
// ============================================================

class Window
{
public:
    Window(int width, int height, const std::string& name);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    Window(Window&&) = delete;
    Window& operator=(Window&&) = delete;

    bool ShouldClose() const;
    void PollEvents() const;

    int GetWidth() const;
    int GetHeight() const;
    const std::string& GetWindowName() const;

    GLFWwindow* GetGLFWwindow() const;

    // En OpenGL GLFW te daba ventana + contexto grafico.
    // En Vulkan solo da la ventana; la surface es el puente
    // que conecta esa ventana con el sistema de presentacion.
    void CreateWindowSurface(VkInstance instance, VkSurfaceKHR* surface) const;

private:
    void InitWindow();

private:
    int m_Width;
    int m_Height;
    std::string m_WindowName;
    GLFWwindow* m_Window = nullptr;
};
