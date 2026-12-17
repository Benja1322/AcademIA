#include "predictivo/GestorPredictivo.hpp"
#include "config/Entorno.h"

#include <curl/curl.h>

#include <iostream>
#include <string>
#include <stdexcept>
#include <functional>


namespace {

    int pruebasSuperadas = 0;

    int pruebasFallidas = 0;


    // ==========================================
    // COMPROBAR INDISPONIBILIDAD
    // ==========================================

    void comprobarIndisponibilidad(
        const std::string& nombre,
        const std::function<void()>& operacion
    ) {

        std::cout
            << "\n==========================================\n"
            << nombre
            << "\n==========================================\n";

        try {

            operacion();

            ++pruebasFallidas;

            std::cerr
                << "PRUEBA FALLIDA: "
                << "La operacion debio ser rechazada.\n";

        } catch (const ErrorGestorPredictivo& error) {

            if (
                error.codigo() ==
                CodigoErrorPredictivo::
                    SERVICIO_NO_DISPONIBLE
            ) {

                ++pruebasSuperadas;

                std::cout
                    << "Codigo esperado: "
                    << "SERVICIO_NO_DISPONIBLE\n";

                std::cout
                    << "Mensaje: "
                    << error.what()
                    << '\n';

                std::cout
                    << "PRUEBA SUPERADA\n";

            } else {

                ++pruebasFallidas;

                std::cerr
                    << "PRUEBA FALLIDA: "
                    << "Codigo de error inesperado.\n";

                std::cerr
                    << error.what()
                    << '\n';

            }

        } catch (const std::exception& error) {

            ++pruebasFallidas;

            std::cerr
                << "PRUEBA FALLIDA: "
                << "Excepcion no esperada.\n";

            std::cerr
                << error.what()
                << '\n';

        }

    }

}


// ==============================================
// PROGRAMA PRINCIPAL
// ==============================================

int main() {

    if (
        curl_global_init(CURL_GLOBAL_DEFAULT)
            != CURLE_OK
    ) {

        std::cerr
            << "No fue posible inicializar libcurl.\n";

        return 1;

    }

    try {

        Entorno::cargar();

        GestorPredictivo gestor;


        // ======================================
        // PRUEBA 1: CONSULTAR SALUD
        // ======================================

        comprobarIndisponibilidad(

            "PRUEBA 1: CONSULTA DE SALUD",

            [&]() {

                gestor.consultarSalud();

            }

        );


        // ======================================
        // PRUEBA 2: CONSULTAR MODELO
        // ======================================

        comprobarIndisponibilidad(

            "PRUEBA 2: CONSULTA DEL MODELO",

            [&]() {

                gestor.consultarModelo();

            }

        );


        // ======================================
        // PRUEBA 3: SOLICITAR PREDICCION
        // ======================================

        comprobarIndisponibilidad(

            "PRUEBA 3: SOLICITUD DE PREDICCION",

            [&]() {

                gestor.obtenerPrediccion("2");

            }

        );


    } catch (const std::exception& error) {

        std::cerr
            << "ERROR GENERAL: "
            << error.what()
            << '\n';

        curl_global_cleanup();

        return 1;

    }


    // ==========================================
    // RESUMEN FINAL
    // ==========================================

    std::cout
        << "\n==========================================\n"
        << "RESUMEN DE PRUEBAS DE INDISPONIBILIDAD\n"
        << "==========================================\n";

    std::cout
        << "Pruebas superadas: "
        << pruebasSuperadas
        << '\n';

    std::cout
        << "Pruebas fallidas: "
        << pruebasFallidas
        << '\n';

    std::cout
        << "Total de pruebas: "
        << pruebasSuperadas + pruebasFallidas
        << '\n';


    if (pruebasFallidas == 0) {

        std::cout
            << "TODAS LAS PRUEBAS FUERON SUPERADAS\n";

    } else {

        std::cout
            << "EXISTEN PRUEBAS PENDIENTES DE CORRECCION\n";

    }

    curl_global_cleanup();

    return pruebasFallidas == 0 ? 0 : 1;

}