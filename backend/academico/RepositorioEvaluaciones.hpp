#pragma once

#include <string>
#include <vector>
#include <optional>


// ==================================================
// EVALUACION
// ==================================================

struct EvaluacionAcademica {

    std::string idEvaluacion;

    std::string nombre;

    std::string tipoEvaluacion;

    std::string fechaInicio;

    std::string fechaFin;

    std::string ponderacion;

    std::string idCurso;

    std::string idAsignatura;

    std::string nombreAsignatura;
};


// ==================================================
// RESULTADO DE EVALUACION
// ==================================================

struct ResultadoEvaluacion {

    std::string idInscripcion;

    std::string idEvaluacion;

    std::optional<int> diaEntrega;

    std::optional<std::string> calificacion;

    bool calificacionTransferida = false;

    std::string rutEstudiante;

    std::string nombreEstudiante;

    std::string nombreEvaluacion;

    std::string ponderacion;

    std::string idCurso;
};


// ==================================================
// REPOSITORIO DE EVALUACIONES
// ==================================================

class RepositorioEvaluaciones {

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