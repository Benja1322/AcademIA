#include "util/Registro.h"

#include <iostream>

std::mutex& Registro::candado() {
    static std::mutex m;
    return m;
}

void Registro::info(const std::string& mensaje) {
    std::lock_guard<std::mutex> bloqueo(candado());
    std::cout << mensaje << std::endl;
}

void Registro::error(const std::string& contexto, const std::string& detalle) {
    std::lock_guard<std::mutex> bloqueo(candado());
    std::cerr << contexto << " " << detalle << std::endl;
}
