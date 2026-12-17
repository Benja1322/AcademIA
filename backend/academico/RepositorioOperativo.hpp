
#pragma once

#include <string>
#include <vector>
#include <optional>


// ==================================================
// PERIODO ACADEMICO
// ==================================================

struct PeriodoAcademico {

    std::string idPeriodo;

    std::string fechaInicio;

    int semestre = 0;
};


// ==================================================
// DOCENTE DISPONIBLE
// ==================================================

struct DocenteDisponible {

    std::string rut;

    std::string nombreDocente;
};


// ==================================================
// CURSO
// ==================================================

struct CursoAcademico {

    std::string idCurso;

    int paralelo = 0;

    bool estado = true;

    std::string idAsignatura;

    std::string nombreAsignatura;

    std::string idPeriodo;

    std::string fechaInicioPeriodo;

    int semestrePeriodo = 0;

    std::string rutFuncionario;

    std::string nombreDocente;
};


// ==================================================
// INSCRIPCION ACADEMICA
// ==================================================

struct InscripcionAcademica {

    std::string idInscripcion;

    int creditosCursados = 0;

    int intentosPrevios = 0;

    std::optional<std::string> resultadoAcademico;

    std::string fechaInscripcion;

    std::optional<std::string> fechaRetiro;

    std::string idCurso;

    std::string rutEstudiante;

    std::string nombreEstudiante;

    std::string idAsignatura;

    std::string nombreAsignatura;
};


// ==================================================
// REPOSITORIO OPERATIVO
// ==================================================

class RepositorioOperativo {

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
    // DOCENTES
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
