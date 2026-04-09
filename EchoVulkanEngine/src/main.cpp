#include "Application.h"

#include <exception>
#include <iostream>

int main()
{
    try
    {
        // En OpenGL aqui solias crear la ventana, inicializar GL y entrar en el
        // bucle principal. Application hace ese trabajo de forma explicita para
        // el stack Vulkan de este ejemplo.
        Application app;
        app.Run();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Excepcion capturada: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    catch (...)
    {
        std::cerr << "Excepcion desconocida." << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
