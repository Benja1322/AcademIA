#pragma once

#include <string>

// Argon2id con los mismos parámetros que usa el backend Python, así ambos aceptan los mismos hashes.
class Hasher {
public:
    static std::string hash(const std::string& contrasena);
    static bool verificar(const std::string& contrasena, const std::string& hash);

private:
    static constexpr unsigned TIEMPO = 3;
    static constexpr unsigned MEMORIA_KIB = 65536;
    static constexpr unsigned PARALELISMO = 4;
    static constexpr unsigned LARGO_HASH = 32;
    static constexpr unsigned LARGO_SAL = 16;
};
