
#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "util/Texto.h"

class GeneradorNombreUsuario {

private:

    static std::string normalizar(
        const std::string& texto
    ) {

        std::string normalizado =
            Texto::normalizarSinTildes(texto);

        std::string resultado;

        for (char caracter : normalizado) {

            if (caracter >= 'a' && caracter <= 'z') {

                resultado += caracter;
            }
        }

        return resultado;
    }

public:

    static std::vector<std::string> generarCandidatos(
        const std::string& nombres,
        const std::string& apellidoPaterno,
        const std::string& apellidoMaterno
    ) {

        std::string nombresLimpios =
            Texto::colapsarEspacios(nombres);

        std::string primerNombre =
            nombresLimpios.substr(
                0,
                nombresLimpios.find(' ')
            );

        std::string nombre =
            normalizar(primerNombre);

        std::string paterno =
            normalizar(apellidoPaterno);

        std::string materno =
            normalizar(apellidoMaterno);

        if (nombre.empty() || paterno.empty()) {

            throw std::invalid_argument(
                "No se puede generar el nombre de usuario."
            );
        }

        std::string base =
            nombre + "." + paterno;

        // Reservar espacio para sufijos numericos.
        if (base.size() > 80) {

            base.resize(80);
        }

        std::vector<std::string> candidatos;

        candidatos.push_back(base);

        std::string candidato = base;

        // Incorporar acumulativamente las letras
        // del apellido materno.
        for (char letra : materno) {

            if (candidato.size() >= 90) {

                break;
            }

            candidato += letra;

            candidatos.push_back(candidato);
        }

        return candidatos;
    }

    static std::string generarConNumero(
        const std::string& base,
        std::size_t numero
    ) {

        if (numero < 2) {

            throw std::invalid_argument(
                "El correlativo debe ser mayor o igual a 2."
            );
        }

        std::string sufijo =
            std::to_string(numero);

        return base.substr(
            0,
            100 - sufijo.size()
        ) + sufijo;
    }
};
