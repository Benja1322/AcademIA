#include "predictivo/GestorPredictivo.hpp"
#include "config/Entorno.h"

#include <curl/curl.h>

#include <iostream>
#include <string>
#include <stdexcept>


namespace {

    void comprobar(
        bool condicion,
        const std::string& mensaje
    ) {

        if (!condicion) {

            throw std::runtime_error(mensaje);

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
        // SOLICITAR PREDICCION
        // ======================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA DE EXTRAPOLACION PREDICTIVA\n"
            << "==========================================\n";

        const auto respuesta =
            gestor.obtenerPrediccion("2");

        std::cout
            << respuesta.dump(4)
            << '\n';


        const auto& contexto =
            respuesta.at("contexto_academico");

        const auto& variables =
            respuesta.at("variables_predictivas");

        const auto& resultado =
            respuesta.at("resultado_predictivo");


        // ======================================
        // VALIDAR CONTEXTO ACADEMICO
        // ======================================

        comprobar(
            contexto.at("id_inscripcion") == "2",
            "Identificador de inscripcion incorrecto."
        );

        comprobar(
            contexto.at("curso_activo") == true,
            "El curso debe estar activo."
        );


        // ======================================
        // VALIDAR VARIABLES PREDICTIVAS
        // ======================================

        comprobar(
            variables.size() == 6,
            "Cantidad de variables incorrecta."
        );

        comprobar(
            variables.at("promedio_dia_60") == 3.5,
            "Promedio incorrecto."
        );

        comprobar(
            variables.at("evaluaciones_entregadas") == 1,
            "Cantidad de entregas incorrecta."
        );

        comprobar(
            variables.at("calificaciones_conocidas") == 1,
            "Cantidad de notas conocidas incorrecta."
        );

        comprobar(
            variables.at("calificaciones_desconocidas") == 0,
            "Cantidad de notas desconocidas incorrecta."
        );

        comprobar(
            variables.at("ponderacion_entregada") == 60.0,
            "La ponderacion debe ser 60."
        );

        comprobar(
            variables.at("num_of_prev_attempts") == 0,
            "Cantidad de intentos incorrecta."
        );

        std::cout
            << "\nVariables predictivas verificadas.\n";


        // ======================================
        // VALIDAR DETECCION DE EXTRAPOLACION
        // ======================================

        comprobar(
            resultado.at("fuera_rango_entrenamiento")
                == true,
            "El modelo debio detectar extrapolacion."
        );

        const auto& variablesFueraRango =
            resultado.at("variables_fuera_de_rango");

        comprobar(
            variablesFueraRango.is_array() &&
            variablesFueraRango.size() == 1,
            "Se esperaba una variable fuera de rango."
        );

        const auto& variable =
            variablesFueraRango.at(0);

        comprobar(
            variable.at("variable")
                == "ponderacion_entregada",
            "Variable fuera de rango incorrecta."
        );

        comprobar(
            variable.at("valor_recibido") == 60.0,
            "Valor recibido incorrecto."
        );

        comprobar(
            variable.at("minimo_entrenamiento") == 0.0,
            "Limite inferior incorrecto."
        );

        comprobar(
            variable.at("maximo_entrenamiento") == 44.0,
            "Limite superior incorrecto."
        );

        std::cout
            << "Extrapolacion detectada correctamente.\n";


        // ======================================
        // VALIDAR ABSTENCION DEL GESTOR
        // ======================================

        comprobar(
            resultado.at("estado_prediccion")
                == "abstencion",
            "El gestor debio abstenerse."
        );

        comprobar(
            resultado.at("genera_alerta") == false,
            "No debe generarse una alerta operativa."
        );

        comprobar(
            resultado.at("prediccion").is_null(),
            "La clasificacion binaria debe ser nula."
        );

        comprobar(
            resultado.at("probabilidad_reprobacion")
                .is_null(),
            "La probabilidad debe ser nula."
        );

        comprobar(
            resultado.at("porcentaje_reprobacion")
                .is_null(),
            "El porcentaje debe ser nulo."
        );

        comprobar(
            resultado.at("clasificacion")
                == "Prediccion no concluyente",
            "Clasificacion de abstencion incorrecta."
        );

        std::cout
            << "Abstencion aplicada correctamente.\n";


        // ======================================
        // VALIDAR ADVERTENCIAS
        // ======================================

        bool advertenciaAbstencion = false;

        for (
            const auto& advertencia :
            resultado.at("advertencias")
        ) {

            if (
                advertencia.is_string() &&
                advertencia.get<std::string>().find(
                    "AcademIA se abstiene"
                ) != std::string::npos
            ) {

                advertenciaAbstencion = true;

            }

        }

        comprobar(
            advertenciaAbstencion,
            "No se encontro la advertencia de abstencion."
        );

        comprobar(
            resultado.at("modelo_experimental") == true,
            "El modelo debe ser experimental."
        );

        comprobar(
            resultado.at("validado_con_datos_chilenos")
                == false,
            "Estado de validacion local incorrecto."
        );

        std::cout
            << "Advertencias verificadas correctamente.\n";


        // ======================================
        // RESULTADO FINAL
        // ======================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA DE EXTRAPOLACION SUPERADA\n"
            << "==========================================\n";

        curl_global_cleanup();

        return 0;

    } catch (const std::exception& error) {

        std::cerr
            << "\nPRUEBA FALLIDA: "
            << error.what()
            << '\n';

        curl_global_cleanup();

        return 1;

    }

}