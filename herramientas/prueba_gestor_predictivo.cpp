#include "predictivo/GestorPredictivo.hpp"
#include "config/Entorno.h"

#include <curl/curl.h>

#include <iostream>
#include <string>
#include <stdexcept>
#include <functional>
#include <cmath>


namespace {

    using Json = nlohmann::json;

    using Codigo = CodigoErrorPredictivo;

    int pruebasSuperadas = 0;

    int pruebasFallidas = 0;


    // ==========================================
    // FUNCIONES AUXILIARES
    // ==========================================

    void comprobar(
        bool condicion,
        const std::string& mensaje
    ) {

        if (!condicion) {

            throw std::runtime_error(mensaje);

        }

    }


    void ejecutarPrueba(
        const std::string& nombre,
        const std::function<void()>& prueba
    ) {

        std::cout
            << "\n==========================================\n"
            << nombre
            << "\n==========================================\n";

        try {

            prueba();

            ++pruebasSuperadas;

            std::cout
                << "PRUEBA SUPERADA\n";

        } catch (const std::exception& error) {

            ++pruebasFallidas;

            std::cerr
                << "PRUEBA FALLIDA: "
                << error.what()
                << '\n';

        }

    }


    void comprobarError(
        Codigo codigoEsperado,
        const std::function<void()>& operacion
    ) {

        try {

            operacion();

        } catch (const ErrorGestorPredictivo& error) {

            comprobar(
                error.codigo() == codigoEsperado,
                "Se obtuvo un codigo de error inesperado."
            );

            std::cout
                << "Error esperado: "
                << error.what()
                << '\n';

            return;

        }

        throw std::runtime_error(
            "La operacion debio ser rechazada."
        );

    }


    // ==========================================
    // CONTEXTO ACADEMICO SIMULADO
    // ==========================================

    DatosPredictivos crearDatosValidos() {

        DatosPredictivos datos;

        datos.idInscripcion = "100";

        datos.idCurso = "100";

        datos.idAsignatura = "PRUEBA001";

        datos.nombreAsignatura = "Asignatura de prueba";

        datos.cursoActivo = true;

        datos.resultadoAcademico.reset();

        datos.fechaInicioPeriodo = "2026-03-02";

        datos.fechaInscripcion = "2026-03-02";

        datos.fechaRetiro.reset();

        datos.fechaCorte = "2026-05-01";

        datos.diasTranscurridos = 61;

        datos.promedioDia60 = 4.5;

        datos.evaluacionesEntregadas = 2;

        datos.calificacionesConocidas = 2;

        datos.calificacionesDesconocidas = 0;

        datos.ponderacionEntregada = 20.0;

        datos.intentosPrevios = 0;

        return datos;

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
        // PRUEBA 1: SALUD DEL SERVICIO
        // ======================================

        ejecutarPrueba(
            "PRUEBA 1: SALUD DEL SERVICIO",
            [&]() {

                const auto respuesta =
                    gestor.consultarSalud();

                std::cout
                    << respuesta.dump(4)
                    << '\n';

                comprobar(
                    respuesta.at("estado")
                        == "disponible",
                    "El servicio no esta disponible."
                );

                comprobar(
                    respuesta.at("servicio")
                        == "ia_predictiva",
                    "Identidad del servicio incorrecta."
                );

            }
        );


        // ======================================
        // PRUEBA 2: INFORMACION DEL MODELO
        // ======================================

        ejecutarPrueba(
            "PRUEBA 2: INFORMACION DEL MODELO",
            [&]() {

                const auto respuesta =
                    gestor.consultarModelo();

                std::cout
                    << respuesta.dump(4)
                    << '\n';

                comprobar(
                    respuesta.at("version")
                        == "2.0.0",
                    "Version incorrecta."
                );

                comprobar(
                    respuesta.at("dia_corte") == 60,
                    "Corte temporal incorrecto."
                );

                comprobar(
                    std::abs(
                        respuesta.at("umbral")
                            .get<double>() - 0.25
                    ) <= 0.000001,
                    "Umbral incorrecto."
                );

                comprobar(
                    respuesta.at(
                        "validado_con_datos_chilenos"
                    ) == false,
                    "Estado de validacion incorrecto."
                );

            }
        );


        // ======================================
        // PRUEBA 3: INSCRIPCION INEXISTENTE
        // ======================================

        ejecutarPrueba(
            "PRUEBA 3: INSCRIPCION INEXISTENTE",
            [&]() {

                comprobarError(
                    Codigo::INSCRIPCION_NO_ENCONTRADA,
                    [&]() {

                        gestor.obtenerPrediccion(
                            "2147483647"
                        );

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 4: CURSO CERRADO REAL
        // ======================================

        ejecutarPrueba(
            "PRUEBA 4: CURSO CERRADO",
            [&]() {

                comprobarError(
                    Codigo::CURSO_CERRADO,
                    [&]() {

                        gestor.obtenerPrediccion("1");

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 5: INSCRIPCION RETIRADA
        // ======================================

        ejecutarPrueba(
            "PRUEBA 5: INSCRIPCION RETIRADA",
            [&]() {

                auto datos = crearDatosValidos();

                datos.fechaRetiro = "2026-04-15";

                datos.resultadoAcademico = "Retirado";

                comprobarError(
                    Codigo::INSCRIPCION_RETIRADA,
                    [&]() {

                        GestorPredictivo::
                            validarElegibilidad(datos);

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 6: RESULTADO DEFINITIVO
        // ======================================

        ejecutarPrueba(
            "PRUEBA 6: RESULTADO DEFINITIVO",
            [&]() {

                auto datos = crearDatosValidos();

                datos.resultadoAcademico = "Aprobado";

                comprobarError(
                    Codigo::
                        RESULTADO_ACADEMICO_DEFINITIVO,
                    [&]() {

                        GestorPredictivo::
                            validarElegibilidad(datos);

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 7: PERIODO FUTURO
        // ======================================

        ejecutarPrueba(
            "PRUEBA 7: PERIODO FUTURO",
            [&]() {

                auto datos = crearDatosValidos();

                datos.diasTranscurridos = -5;

                comprobarError(
                    Codigo::PERIODO_NO_INICIADO,
                    [&]() {

                        GestorPredictivo::
                            validarElegibilidad(datos);

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 8: CORTE INCOMPLETO
        // ======================================

        ejecutarPrueba(
            "PRUEBA 8: CORTE INCOMPLETO",
            [&]() {

                auto datos = crearDatosValidos();

                datos.diasTranscurridos = 59;

                comprobarError(
                    Codigo::CORTE_NO_COMPLETADO,
                    [&]() {

                        GestorPredictivo::
                            validarElegibilidad(datos);

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 9: LIMITE DEL DIA 60
        // ======================================

        ejecutarPrueba(
            "PRUEBA 9: LIMITE DEL DIA 60",
            [&]() {

                auto datos = crearDatosValidos();

                datos.diasTranscurridos = 60;

                comprobarError(
                    Codigo::CORTE_NO_COMPLETADO,
                    [&]() {

                        GestorPredictivo::
                            validarElegibilidad(datos);

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 10: INSCRIPCION POSTERIOR
        // ======================================

        ejecutarPrueba(
            "PRUEBA 10: INSCRIPCION POSTERIOR AL CORTE",
            [&]() {

                auto datos = crearDatosValidos();

                datos.fechaInscripcion = "2026-05-02";

                comprobarError(
                    Codigo::
                        INSCRIPCION_POSTERIOR_AL_CORTE,
                    [&]() {

                        GestorPredictivo::
                            validarElegibilidad(datos);

                    }
                );

            }
        );


        // ======================================
        // PRUEBA 11: INSCRIPCION ELEGIBLE
        // ======================================

        ejecutarPrueba(
            "PRUEBA 11: INSCRIPCION ELEGIBLE",
            [&]() {

                const auto datos =
                    crearDatosValidos();

                GestorPredictivo::
                    validarElegibilidad(datos);

                std::cout
                    << "Inscripcion elegible desde "
                    << "el dia 61.\n";

            }
        );


        // ======================================
        // PRUEBA 12: PREDICCION REAL
        // ======================================

        ejecutarPrueba(
            "PRUEBA 12: PREDICCION DE INSCRIPCION REAL",
            [&]() {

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


                comprobar(
                    contexto.at("id_inscripcion") == "2",
                    "Identificador incorrecto."
                );

                comprobar(
                    variables.size() == 6,
                    "Cantidad de variables incorrecta."
                );

                comprobar(
                    variables.at("promedio_dia_60")
                        .is_null(),
                    "El promedio debe ser nulo."
                );

                comprobar(
                    variables.at(
                        "evaluaciones_entregadas"
                    ) == 0,
                    "No deben existir entregas."
                );

                comprobar(
                    variables.at(
                        "calificaciones_conocidas"
                    ) == 0,
                    "No deben existir notas conocidas."
                );

                comprobar(
                    variables.at(
                        "calificaciones_desconocidas"
                    ) == 0,
                    "Cantidad de notas desconocidas incorrecta."
                );

                comprobar(
                    variables.at(
                        "ponderacion_entregada"
                    ) == 0.0,
                    "Ponderacion incorrecta."
                );

                comprobar(
                    variables.at(
                        "num_of_prev_attempts"
                    ) == 0,
                    "Cantidad de intentos incorrecta."
                );

                comprobar(
                    resultado.at("estado_prediccion")
                        == "disponible",
                    "La prediccion debe estar disponible."
                );

                comprobar(
                    resultado.at("genera_alerta") == true,
                    "Se esperaba una alerta experimental."
                );

                comprobar(
                    resultado.at("prediccion") == 1,
                    "Clasificacion incorrecta."
                );

                comprobar(
                    resultado.at(
                        "fuera_rango_entrenamiento"
                    ) == false,
                    "No se esperaba extrapolacion."
                );

                comprobar(
                    resultado.at("modelo_experimental")
                        == true,
                    "El modelo debe ser experimental."
                );

                comprobar(
                    resultado.at(
                        "validado_con_datos_chilenos"
                    ) == false,
                    "Validacion local incorrecta."
                );

                const double probabilidad =
                    resultado.at(
                        "probabilidad_reprobacion"
                    ).get<double>();

                comprobar(
                    std::isfinite(probabilidad) &&
                    std::abs(
                        probabilidad -
                        0.6153564487524571
                    ) <= 0.000001,
                    "Probabilidad diferente a la esperada."
                );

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
        << "RESUMEN DE PRUEBAS\n"
        << "==========================================\n"
        << "Pruebas superadas: "
        << pruebasSuperadas
        << '\n'
        << "Pruebas fallidas: "
        << pruebasFallidas
        << '\n'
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