#pragma once

#include <string>
#include <vector>
#include <optional>

#include "RepositorioEvaluaciones.hpp"


class GestorEvaluaciones {

private:

    RepositorioEvaluaciones repo_;


public:

    // ==============================================
    // EVALUACIONES
    // ==============================================

    std::vector<EvaluacionAcademica> evaluaciones(
        const std::string& idCurso
    ) const;


    std::optional<EvaluacionAcademica> obtenerEvaluacion(
        const std::string& idEvaluacion
    ) const;


    bool crearEvaluacion(
        const EvaluacionAcademica& evaluacion
    ) const;


    bool editarEvaluacion(
        const EvaluacionAcademica& evaluacion
    ) const;


    bool eliminarEvaluacion(
        const std::string& idEvaluacion
    ) const;


    // ==============================================
    // RESULTADOS DE EVALUACION
    // ==============================================

    std::vector<ResultadoEvaluacion> resultados(
        const std::string& idCurso = "",
        const std::string& idEvaluacion = "",
        const std::string& idInscripcion = "",
        const std::string& rutEstudiante = ""
    ) const;


    std::optional<ResultadoEvaluacion> obtenerResultado(
        const std::string& idInscripcion,
        const std::string& idEvaluacion
    ) const;


    bool registrarResultado(
        const ResultadoEvaluacion& resultado
    ) const;


    bool editarResultado(
        const ResultadoEvaluacion& resultado
    ) const;


    bool eliminarResultado(
        const std::string& idInscripcion,
        const std::string& idEvaluacion
    ) const;

};