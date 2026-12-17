#ifndef GESTOR_PREDICTIVO_HPP
#define GESTOR_PREDICTIVO_HPP

#include "predictivo/ClientePredictivo.hpp"
#include "predictivo/RepositorioPredictivo.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <stdexcept>
#include <functional>


// ==========================================
// EXCEPCIONES DEL GESTOR PREDICTIVO
// ==========================================

enum class CodigoErrorPredictivo {

    INSCRIPCION_NO_ENCONTRADA,

    CURSO_CERRADO,

    INSCRIPCION_RETIRADA,

    RESULTADO_ACADEMICO_DEFINITIVO,

    PERIODO_NO_INICIADO,

    CORTE_NO_COMPLETADO,

    INSCRIPCION_POSTERIOR_AL_CORTE,

    SERVICIO_NO_DISPONIBLE,

    RESPUESTA_INVALIDA,

    RECOMENDACIONES_NO_DISPONIBLES

};


class ErrorGestorPredictivo
    : public std::runtime_error {

public:

    ErrorGestorPredictivo(
        CodigoErrorPredictivo codigo,
        const std::string& mensaje
    );

    CodigoErrorPredictivo codigo() const noexcept;

private:

    CodigoErrorPredictivo codigoError;

};


// ==========================================
// GESTOR PREDICTIVO
// ==========================================

class GestorPredictivo {

public:

    GestorPredictivo() = default;


    // ======================================
    // CONSULTAS DEL SERVICIO PREDICTIVO
    // ======================================

    nlohmann::json consultarSalud() const;

    nlohmann::json consultarModelo() const;


    // ======================================
    // PREDICCION ACADEMICA
    // ======================================

    nlohmann::json obtenerPrediccion(
        const std::string& idInscripcion
    ) const;


    // ======================================
    // RECOMENDACIONES ACADEMICAS (POR REGLAS)
    // ======================================

    // "autorizar" recibe los datos de la inscripcion
    // antes de generar recomendaciones y debe lanzar una
    // excepcion si el usuario no tiene acceso.
    //
    // Con audienciaEstudiante = true no se devuelve
    // el resultado predictivo, solo recomendaciones.

    nlohmann::json obtenerRecomendaciones(
        const std::string& idInscripcion,
        const std::function<
            void(const DatosPredictivos&)
        >& autorizar,
        bool audienciaEstudiante
    ) const;


    // ======================================
    // VALIDACION DE ELEGIBILIDAD
    // ======================================

    static void validarElegibilidad(
        const DatosPredictivos& datos
    );


private:

    RepositorioPredictivo repositorio;


    DatosPredictivos cargarDatos(
        const std::string& idInscripcion
    ) const;

    static nlohmann::json predecirConDatos(
        const DatosPredictivos& datos
    );

    static void validarRespuestaRecomendacion(
        const nlohmann::json& respuesta
    );


    // ======================================
    // VALIDACION DE RESPUESTAS
    // ======================================

    static void validarRespuestaSalud(
        const nlohmann::json& respuesta
    );

    static void validarRespuestaModelo(
        const nlohmann::json& respuesta
    );

    static void validarRespuestaPrediccion(
        const nlohmann::json& respuesta
    );


    // ======================================
    // CONSTRUCCION DEL RESULTADO
    // ======================================

    static nlohmann::json construirResultado(
        const DatosPredictivos& datos,
        const nlohmann::json& prediccion
    );

};

#endif