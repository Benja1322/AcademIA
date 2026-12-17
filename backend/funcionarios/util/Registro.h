#pragma once

#include <mutex>
#include <string>

// Mensajes a la consola del backend; el mutex evita que se mezclen las líneas de distintos hilos.
class Registro {
public:
    static void info(const std::string& mensaje);
    static void error(const std::string& contexto, const std::string& detalle);

private:
    static std::mutex& candado();
};
