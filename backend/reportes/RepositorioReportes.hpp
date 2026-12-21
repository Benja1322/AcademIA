#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>


// ==================================================
// REPOSITORIO DE REPORTES ACADEMICOS
// ==================================================
//
// Consultas de solo lectura. Definiciones usadas:
//
// - Promedio de una inscripcion: promedio ponderado de
//   las evaluaciones con nota (sum(nota * ponderacion) /
//   sum(ponderacion calificada)). Escala 1,0 a 7,0.
// - Ponderacion evaluada: suma de las ponderaciones (%)
//   de las evaluaciones que ya tienen nota.
// - Estado: Aprobado, Reprobado, Retirado o En curso.
// - Tasa de aprobacion: aprobados / (aprobados + reprobados).
// - En riesgo: inscripciones en curso con promedio < 4,0.

// Limite por carrera (ver AlcanceCarrera). Sin valores,
// las consultas no se restringen.
struct AlcanceReporte {

    std::optional<std::string> carreras = std::nullopt;

    // Cursos propios de un jefe que ademas es docente.
    std::optional<std::string> docente = std::nullopt;
};


class RepositorioReportes {

public:

    // Periodos academicos para los filtros.
    nlohmann::json periodos() const;

    // Indicadores por curso. Filtros opcionales.
    nlohmann::json resumenCursos(
        const std::optional<int>& idPeriodo,
        const std::optional<std::string>& rutDocente,
        const AlcanceReporte& alcance = {}
    ) const;

    // Indicadores agregados con los mismos filtros.
    nlohmann::json totales(
        const std::optional<int>& idPeriodo,
        const std::optional<std::string>& rutDocente,
        const AlcanceReporte& alcance = {}
    ) const;

    // Encabezado e indicadores de un curso.
    std::optional<nlohmann::json> curso(
        int idCurso,
        const AlcanceReporte& alcance = {}
    ) const;

    // Estudiantes de un curso con su situacion.
    nlohmann::json estudiantesCurso(
        int idCurso,
        const AlcanceReporte& alcance = {}
    ) const;

    // Evaluaciones de un curso con sus estadisticas.
    nlohmann::json evaluacionesCurso(
        int idCurso,
        const AlcanceReporte& alcance = {}
    ) const;

    // Asignaturas de un estudiante con su situacion.
    nlohmann::json asignaturasEstudiante(
        const std::string& rutEstudiante
    ) const;

};
