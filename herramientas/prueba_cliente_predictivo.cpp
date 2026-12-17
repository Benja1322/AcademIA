#include "predictivo/ClientePredictivo.hpp"
#include "config/Entorno.h"

#include <curl/curl.h>

#include <iostream>
#include <cmath>
#include <stdexcept>


int main() {

    // ==========================================
    // INICIALIZACION
    // ==========================================

    if (
        curl_global_init(CURL_GLOBAL_DEFAULT)
        != CURLE_OK
    ) {

        std::cerr
            << "No fue posible inicializar CURL.\n";

        return 1;

    }

    int codigoSalida = 0;

    try {

        Entorno::cargar();

        ClientePredictivo cliente;


        // ==========================================
        // PRUEBA 1: DISPONIBILIDAD
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 1: DISPONIBILIDAD\n"
            << "==========================================\n";

        const auto salud = cliente.salud();

        std::cout
            << salud.dump(4)
            << "\n";

        if (
            salud.at("estado") != "disponible" ||
            salud.at("servicio") != "ia_predictiva"
        ) {

            throw std::runtime_error(
                "Respuesta de disponibilidad incorrecta."
            );

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 2: INFORMACION DEL MODELO
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 2: INFORMACION DEL MODELO\n"
            << "==========================================\n";

        const auto modelo = cliente.modelo();

        std::cout
            << modelo.dump(4)
            << "\n";

        if (
            modelo.at("version") != "2.0.0" ||
            modelo.at("dia_corte") != 60 ||
            modelo.at("umbral") != 0.25 ||
            modelo.at("validado_con_datos_chilenos") != false
        ) {

            throw std::runtime_error(
                "Informacion del modelo incorrecta."
            );

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 3: PREDICCION
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 3: PREDICCION\n"
            << "==========================================\n";

        const nlohmann::json datos = {

            {"promedio_dia_60", 6.5},
            {"evaluaciones_entregadas", 3},
            {"calificaciones_conocidas", 3},
            {"calificaciones_desconocidas", 0},
            {"ponderacion_entregada", 30.0},
            {"num_of_prev_attempts", 0}

        };

        const auto prediccion =
            cliente.predecir(datos);

        std::cout
            << prediccion.dump(4)
            << "\n";

        const double probabilidad =
            prediccion.at(
                "probabilidad_reprobacion"
            ).get<double>();

        if (
            !std::isfinite(probabilidad) ||
            std::abs(
                probabilidad - 0.13649252546525023
            ) > 0.000001 ||
            prediccion.at("genera_alerta") != false ||
            prediccion.at("fuera_rango_entrenamiento") != false ||
            prediccion.at("version_modelo") != "2.0.0"
        ) {

            throw std::runtime_error(
                "Resultado predictivo incorrecto."
            );

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 4: CODIFICACION UTF-8
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 4: CODIFICACION UTF-8\n"
            << "==========================================\n";

        const std::string nombre =
            modelo.at(
                "nombre_modelo"
            ).get<std::string>();

        const std::string nombreEsperado =
            "Predicci\xC3\xB3n de reprobaci\xC3\xB3n AcademIA";

        std::cout
            << "Nombre del modelo: "
            << nombre
            << "\n";

        if (nombre != nombreEsperado) {

            throw std::runtime_error(
                "El nombre del modelo no coincide "
                "con la cadena UTF-8 esperada."
            );

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 5: DATOS INVALIDOS
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 5: DATOS INVALIDOS\n"
            << "==========================================\n";

        auto datosInvalidos = datos;

        datosInvalidos["promedio_dia_60"] = 8.0;

        bool errorControlado = false;

        try {

            cliente.predecir(datosInvalidos);

        } catch (const ErrorClientePredictivo& e) {

            std::cout
                << "Excepcion recibida: "
                << e.what()
                << "\n";

            errorControlado =
                std::string(e.what()) ==
                "El servicio predictivo rechazo "
                "los datos academicos enviados.";

        }

        if (!errorControlado) {

            throw std::runtime_error(
                "No se recibio la excepcion esperada."
            );

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // RESULTADO FINAL
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "TODAS LAS PRUEBAS FUERON SUPERADAS\n"
            << "==========================================\n";

    } catch (const std::exception& e) {

        std::cerr
            << "\nERROR EN LA PRUEBA: "
            << e.what()
            << "\n";

        codigoSalida = 1;

    }

    curl_global_cleanup();

    return codigoSalida;

}