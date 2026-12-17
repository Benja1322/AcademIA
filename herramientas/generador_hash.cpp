#include "seguridad/Hasher.h"

#include <iostream>
#include <string>
#include <stdexcept>

int main() {

    try {

        std::string contrasena;
        std::string confirmacion;

        // Leer la contrasena desde la entrada estandar.

        if (!std::getline(std::cin, contrasena)) {

            throw std::runtime_error(
                "No se pudo leer la contrasena."
            );
        }

        if (!std::getline(std::cin, confirmacion)) {

            throw std::runtime_error(
                "No se pudo leer la confirmacion."
            );
        }

        // Validaciones para la cuenta inicial.

        if (contrasena.size() < 12) {

            throw std::runtime_error(
                "La contrasena debe tener al menos 12 caracteres."
            );
        }

        if (contrasena != confirmacion) {

            throw std::runtime_error(
                "Las contrasenas no coinciden."
            );
        }

        // Generar hash mediante AcademIA.

        const std::string hash =
            Hasher::hash(contrasena);

        // Verificar el hash generado.

        if (!Hasher::verificar(contrasena, hash)) {

            throw std::runtime_error(
                "No fue posible verificar el hash generado."
            );
        }

        std::cout
            << "\nHash Argon2id generado correctamente.\n";

        std::cout
            << "Verificacion: CORRECTA\n\n";

        std::cout
            << hash
            << "\n";

        return 0;

    } catch (const std::exception& e) {

        std::cerr
            << "[ERROR] "
            << e.what()
            << "\n";

        return 1;
    }
}