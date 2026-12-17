#pragma once

#include <string>
#include <optional>

#include <nlohmann/json.hpp>


// ==================================================
// DATOS PREDICTIVOS
// ==================================================

struct DatosPredictivos {

    // Identificacion academica.

    std::string idInscripcion;

    std::string idCurso;

    std::string rutEstudiante;

    std::string rutDocente;

    std::string idAsignatura;

    std::string nombreAsignatura;


    // Contexto academico.

    bool cursoActivo = false;

    std::optional<std::string> resultadoAcademico;

    std::string fechaInicioPeriodo;

    std::string fechaInscripcion;

    std::optional<std::string> fechaRetiro;

    std::string fechaCorte;

    int diasTranscurridos = 0;


    // Variables predictivas.

    std::optional<double> promedioDia60;

    int evaluacionesEntregadas = 0;

    int calificacionesConocidas = 0;

    int calificacionesDesconocidas = 0;

    double ponderacionEntregada = 0.0;

    int intentosPrevios = 0;


    // Convertir exclusivamente las variables
    // predictivas al formato requerido por FastAPI.

    nlohmann::json variablesJson() const;

};


// ==================================================
// REPOSITORIO PREDICTIVO
// ==================================================

class RepositorioPredictivo {

public:

    static constexpr int DIA_CORTE = 60;


    // Obtener los datos de una inscripcion academica.
    //
    // Devuelve std::nullopt si la inscripcion
    // solicitada no existe.

    std::optional<DatosPredictivos> obtenerDatos(
        const std::string& idInscripcion
    ) const;

};