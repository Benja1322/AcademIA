#pragma once

#include <string>
#include <vector>
#include <optional>

#include "RepositorioAcademico.hpp"


class GestorAcademico {

private:

    RepositorioAcademico repo_;


public:

    // ==========================================
    // ASIGNATURAS
    // ==========================================

    std::vector<Asignatura> asignaturas() const;

    std::optional<Asignatura> obtenerAsignatura(
        const std::string& idAsignatura
    ) const;

    bool crearAsignatura(
        const Asignatura& asignatura
    ) const;

    bool editarAsignatura(
        const Asignatura& asignatura
    ) const;


    // ==========================================
    // MALLAS CURRICULARES
    // ==========================================

    std::vector<MallaCurricular> mallas(
        const std::string& idCarrera = ""
    ) const;

    std::optional<MallaCurricular> obtenerMalla(
        const std::string& idMalla
    ) const;

    bool crearMalla(
        const MallaCurricular& malla
    ) const;


    // ==========================================
    // TRAYECTORIA ACADEMICA
    // ==========================================

    std::optional<EstudianteMalla> trayectoriaActual(
        const std::string& rutEstudiante
    ) const;

    std::vector<EstudianteMalla> historialTrayectoria(
        const std::string& rutEstudiante
    ) const;

    bool asignarMalla(
        const std::string& rutEstudiante,
        const std::string& idMalla,
        const std::string& fechaIngreso
    ) const;

    bool cambiarEstadoTrayectoria(
        const std::string& idEstudianteMalla,
        const std::string& estado,
        const std::optional<std::string>& fechaTermino
    ) const;

};