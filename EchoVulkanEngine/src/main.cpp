// ============================================================
// main.cpp
// Punto de entrada del programa.
// Aquí mantenemos el arranque lo más limpio posible.
// ============================================================

#include "Application.h"

#include <iostream>
#include <exception>

int main()
{
    try
    {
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