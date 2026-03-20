#pragma once

// ============================================================
// Application.h
// Clase principal de la aplicación.
// Aquí declaramos la estructura general de nuestro programa:
// - Crear ventana
// - Crear instancia de Vulkan
// - Ejecutar el bucle principal
// - Liberar recursos al cerrar
// ============================================================

// GLFW se incluirá junto con Vulkan.
// La macro GLFW_INCLUDE_VULKAN hace que GLFW incluya vulkan.h por nosotros.
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <string>

class Application
{
public:
    // Constructor / destructor
    Application();
    ~Application();

    // Método principal de ejecución de la app.
    void Run();

private:
    // ========================================================
    // Métodos internos de ciclo de vida
    // ========================================================

    // Inicializa todos los sistemas necesarios al arrancar.
    void Init();

    // Bucle principal de la aplicación.
    void MainLoop();

    // Libera todos los recursos antes de cerrar.
    void Cleanup();

    // ========================================================
    // Métodos de inicialización por subsistemas
    // ========================================================

    // Inicializa GLFW y crea la ventana.
    void InitWindow();

    // Inicializa los elementos básicos de Vulkan.
    void InitVulkan();

    // Crea la instancia de Vulkan.
    void CreateInstance();

private:
    // ========================================================
    // Datos de la aplicación
    // ========================================================

    // Tamaño inicial de la ventana.
    const uint32_t m_WindowWidth = 1280;
    const uint32_t m_WindowHeight = 720;

    // Título de la ventana.
    const std::string m_WindowTitle = "Aprendiendo Vulkan";

    // Puntero a la ventana creada por GLFW.
    GLFWwindow* m_Window = nullptr;

    // Instancia principal de Vulkan.
    VkInstance m_Instance = VK_NULL_HANDLE;
};
