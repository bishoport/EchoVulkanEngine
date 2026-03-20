// ============================================================
// Application.cpp
// Implementación de la clase principal Application.
// ============================================================

#include "Application.h"

#include <iostream>
#include <stdexcept>

// ============================================================
// Constructor / Destructor
// ============================================================

Application::Application()
{
    // De momento no hacemos nada especial aquí.
    // La inicialización real se hará en Init().
}

Application::~Application()
{
    // Tampoco liberamos aquí por ahora.
    // Usaremos Cleanup() de forma explícita desde Run().
}

// ============================================================
// Método principal
// ============================================================

void Application::Run()
{
    // Punto de entrada de la lógica principal.
    // El orden será siempre:
    // 1. Inicializar
    // 2. Ejecutar loop
    // 3. Liberar recursos

    Init();
    MainLoop();
    Cleanup();
}

// ============================================================
// Inicialización general
// ============================================================

void Application::Init()
{
    InitWindow();
    InitVulkan();
}

// ============================================================
// Inicialización de la ventana
// ============================================================

void Application::InitWindow()
{
    // Inicializamos GLFW.
    if (!glfwInit())
    {
        throw std::runtime_error("Error: no se pudo inicializar GLFW.");
    }

    // Le indicamos a GLFW que NO cree un contexto OpenGL,
    // porque vamos a usar Vulkan.
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    // Permitimos que la ventana se pueda redimensionar.
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    // Creamos la ventana.
    m_Window = glfwCreateWindow(
        static_cast<int>(m_WindowWidth),
        static_cast<int>(m_WindowHeight),
        m_WindowTitle.c_str(),
        nullptr,
        nullptr
    );

    if (!m_Window)
    {
        glfwTerminate();
        throw std::runtime_error("Error: no se pudo crear la ventana GLFW.");
    }

    std::cout << "Ventana creada correctamente." << std::endl;
}

// ============================================================
// Inicialización básica de Vulkan
// ============================================================

void Application::InitVulkan()
{
    // En esta fase inicial, Vulkan solo creará la instancia.
    CreateInstance();
}

// ============================================================
// Creación de la instancia Vulkan
// ============================================================

void Application::CreateInstance()
{
    // --------------------------------------------------------
    // VkApplicationInfo:
    // Estructura informativa sobre la aplicación y el motor.
    // Vulkan no la usa para lógica interna crítica, pero sirve
    // para dar contexto al driver y a herramientas de depuración.
    // --------------------------------------------------------
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Aprendiendo Vulkan";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "MiMotor";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);

    // Aquí indicamos la versión de la API de Vulkan que queremos usar.
    // 1.3 es una buena base moderna si tu SDK/driver la soporta.
    appInfo.apiVersion = VK_API_VERSION_1_3;

    // --------------------------------------------------------
    // GLFW nos dice qué extensiones necesita Vulkan para poder
    // interoperar con el sistema de ventanas.
    // Estas extensiones cambian según plataforma.
    // --------------------------------------------------------
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    if (!glfwExtensions || glfwExtensionCount == 0)
    {
        throw std::runtime_error("Error: no se pudieron obtener las extensiones requeridas por GLFW.");
    }

    // --------------------------------------------------------
    // VkInstanceCreateInfo:
    // Estructura principal para crear la instancia Vulkan.
    // --------------------------------------------------------
    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    // Extensiones necesarias para crear surfaces con la ventana.
    createInfo.enabledExtensionCount = glfwExtensionCount;
    createInfo.ppEnabledExtensionNames = glfwExtensions;

    // De momento no activamos validation layers.
    createInfo.enabledLayerCount = 0;
    createInfo.ppEnabledLayerNames = nullptr;

    // --------------------------------------------------------
    // Creamos la instancia.
    // --------------------------------------------------------
    VkResult result = vkCreateInstance(&createInfo, nullptr, &m_Instance);
    if (result != VK_SUCCESS)
    {
        throw std::runtime_error("Error: no se pudo crear la instancia de Vulkan.");
    }

    std::cout << "Instancia Vulkan creada correctamente." << std::endl;
}

// ============================================================
// Bucle principal
// ============================================================

void Application::MainLoop()
{
    // Mientras la ventana no reciba la orden de cerrarse,
    // seguimos procesando eventos.
    while (!glfwWindowShouldClose(m_Window))
    {
        // Procesa eventos del sistema:
        // teclado, ratón, cerrar ventana, etc.
        glfwPollEvents();
    }
}

// ============================================================
// Liberación de recursos
// ============================================================

void Application::Cleanup()
{
    // Importante: destruir en orden inverso aproximado al de creación.

    // Destruimos la instancia de Vulkan si existe.
    if (m_Instance != VK_NULL_HANDLE)
    {
        vkDestroyInstance(m_Instance, nullptr);
        m_Instance = VK_NULL_HANDLE;
    }

    // Destruimos la ventana si existe.
    if (m_Window)
    {
        glfwDestroyWindow(m_Window);
        m_Window = nullptr;
    }

    // Finalizamos GLFW.
    glfwTerminate();

    std::cout << "Recursos liberados correctamente." << std::endl;
}