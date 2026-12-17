
#pragma once

#include <string>
#include <vector>
#include <optional>

#include "RepositorioOperativo.hpp"


class GestorOperativo {

private:

    RepositorioOperativo repo_;


public:

    // ==============================================
    // PERIODOS ACADEMICOS
    // ==============================================

    std::vector<PeriodoAcademico> periodos() const;

    std::optional<PeriodoAcademico> obtenerPeriodo(
        const std::string& idPeriodo
    ) const;

    bool crearPeriodo(
        const PeriodoAcademico& periodo
    ) const;

    bool editarPeriodo(
        const PeriodoAcademico& periodo
    ) const;


    // ==============================================
    // DOCENTES DISPONIBLES
    // ==============================================

    std::vector<DocenteDisponible> docentes() const;


    // ==============================================
    // CURSOS
    // ==============================================

    std::vector<CursoAcademico> cursos(
        const std::string& idPeriodo = "",
        const std::string& idAsignatura = "",
        const std::string& rutFuncionario = ""
    ) const;

    std::optional<CursoAcademico> obtenerCurso(
        const std::string& idCurso
    ) const;

    bool crearCurso(
        const CursoAcademico& curso
    ) const;

    bool editarCurso(
        const CursoAcademico& curso
    ) const;

    bool cerrarCurso(
        const std::string& idCurso
    ) const;


    // ==============================================
    // INSCRIPCIONES ACADEMICAS
    // ==============================================

    std::vector<InscripcionAcademica> inscripciones(
        const std::string& idCurso = "",
        const std::string& rutEstudiante = ""
    ) const;

    std::optional<InscripcionAcademica> obtenerInscripcion(
        const std::string& idInscripcion
    ) const;

    bool crearInscripcion(
        const InscripcionAcademica& inscripcion
    ) const;

    bool retirarInscripcion(
        const std::string& idInscripcion,
        const std::string& fechaRetiro
    ) const;

};
