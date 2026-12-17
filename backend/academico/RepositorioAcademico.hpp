#pragma once

#include <string>
#include <vector>
#include <optional>


// ==================================================
// ASIGNATURA
// ==================================================

struct Asignatura {

    std::string idAsignatura;

    std::string nombre;

    int creditos = 0;

};


// ==================================================
// MALLA CURRICULAR
// ==================================================

struct MallaCurricular {

    std::string idMalla;

    std::string idCarrera;

    std::string nombreCarrera;

    std::string nombre;

    int anioVigencia = 0;

    int cantidadSemestres = 0;

    bool estado = true;

};


// ==================================================
// TRAYECTORIA ACADEMICA
// ==================================================

struct EstudianteMalla {

    std::string idEstudianteMalla;

    std::string rutEstudiante;

    std::string idMalla;

    std::string nombreMalla;

    std::string idCarrera;

    std::string nombreCarrera;

    std::string fechaIngreso;

    std::optional<std::string> fechaTermino;

    std::string estado;

};


// ==================================================
// REPOSITORIO ACADEMICO
// ==================================================

class RepositorioAcademico {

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