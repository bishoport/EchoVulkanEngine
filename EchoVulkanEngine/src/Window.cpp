#include "window.h"

#include <stdexcept>

Window::Window(int width, int height, const std::string& name) : m_Width{ width }, m_Height{ height }, m_WindowName{ name }
{
    InitWindow();
}

Window::~Window()
{
    if (m_Window != nullptr)
    {
        glfwDestroyWindow(m_Window);
        m_Window = nullptr;
    }

    glfwTerminate();
}

void Window::InitWindow()
{
    if (!glfwInit())
    {
        throw std::runtime_error("Error: no se pudo inicializar GLFW.");
    }

    // GLFW no debe crear un contexto OpenGL. La ventana existe, pero
    // el stack grafico real se montara despues con Vulkan.
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    m_Window = glfwCreateWindow(m_Width, m_Height, m_WindowName.c_str(), nullptr, nullptr);

    if (m_Window == nullptr)
    {
        glfwTerminate();
        throw std::runtime_error("Error: no se pudo crear la ventana GLFW.");
    }
}

bool Window::ShouldClose() const
{
    return glfwWindowShouldClose(m_Window);
}

void Window::PollEvents() const
{
    glfwPollEvents();
}

int Window::GetWidth() const
{
    return m_Width;
}

int Window::GetHeight() const
{
    return m_Height;
}

const std::string& Window::GetWindowName() const
{
    return m_WindowName;
}

GLFWwindow* Window::GetGLFWwindow() const
{
    return m_Window;
}

void Window::CreateWindowSurface(VkInstance instance, VkSurfaceKHR* surface) const
{
    // GLFW conoce la plataforma de ventana activa y crea la surface
    // nativa adecuada para que Vulkan pueda presentar imagenes.
    if (glfwCreateWindowSurface(instance, m_Window, nullptr, surface) != VK_SUCCESS)
    {
        throw std::runtime_error("Error: no se pudo crear la surface de Vulkan para la ventana.");
    }
}
