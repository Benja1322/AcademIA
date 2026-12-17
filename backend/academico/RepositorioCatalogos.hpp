#pragma once

#include <optional>
#include <string>
#include <vector>


// ==================================================
// FACULTAD
// ==================================================

struct FacultadAcademica {

    std::string id;

    std::string nombre;

    bool estado = true;
};


// ==================================================
// CARRERA
// ==================================================

struct CarreraAcademica {

    std::string id;

    std::string nombre;

    std::string idFacultad;

    std::string nombreFacultad;

    bool estado = true;
};


// ==================================================
// RAMO DE UNA MALLA CURRICULAR
// ==================================================

struct RamoMalla {

    std::string idRamo;

    std::string idMalla;

    std::string idAsignatura;

    std::string nombre;

    int numeroSemestre = 0;

    std::string tipoRamo;

    int creditos = 0;
};


// ==================================================
// PRERREQUISITO DE UNA MALLA CURRICULAR
// ==================================================

struct PrerrequisitoMalla {

    std::string idRamo;

    std::string nombreRamo;

    std::string idRamoRequerido;

    std::string nombreRamoRequerido;
};


// ==================================================
// FICHA ACADEMICA DEL ESTUDIANTE
// ==================================================

struct FichaAcademica {

    // Datos personales.

    std::string rut;

    std::string nombres;

    std::string apellidoPaterno;

    std::optional<std::string> apellidoMaterno;

    std::string correo;

    bool estado = true;


    // Trayectoria academica vigente.

    std::optional<std::string> idEstudianteMalla;

    std::optional<std::string> idCarrera;

    std::optional<std::string> nombreCarrera;

    std::optional<std::string> idFacultad;

    std::optional<std::string> nombreFacultad;

    std::optional<std::string> idMalla;

    std::optional<std::string> nombreMalla;

    std::optional<std::string> fechaIngreso;

    std::optional<std::string> estadoTrayectoria;


    // Ramos pertenecientes a la malla curricular.

    std::vector<RamoMalla> ramosMalla;
};


// ==================================================
// REPOSITORIO DE CATALOGOS ACADEMICOS
// ==================================================

class RepositorioCatalogos {

public:

    // ==============================================
    // FACULTADES
    // ==============================================

    std::vector<FacultadAcademica>
    facultades() const;

    bool crearFacultad(
        const FacultadAcademica& facultad
    ) const;

    bool editarFacultad(
        const FacultadAcademica& facultad
    ) const;

    bool cambiarEstadoFacultad(
        const std::string& id,
        bool estado
    ) const;


    // ==============================================
    // CARRERAS
    // ==============================================

    std::vector<CarreraAcademica>
    carreras() const;

    bool crearCarrera(
        const CarreraAcademica& carrera
    ) const;

    bool editarCarrera(
        const CarreraAcademica& carrera
    ) const;

    bool cambiarEstadoCarrera(
        const std::string& id,
        bool estado
    ) const;


    // ==============================================
    // MALLAS CURRICULARES
    // ==============================================

    bool actualizarMalla(
        const std::string& idMalla,
        const std::string& nombre,
        int anioVigencia,
        int cantidadSemestres,
        bool estado
    ) const;


    // ==============================================
    // RAMOS DE LA MALLA CURRICULAR
    // ==============================================

    std::vector<RamoMalla>
    ramosMalla(
        const std::string& idMalla
    ) const;

    bool asociarAsignatura(
        const std::string& idMalla,
        const std::string& idAsignatura,
        int numeroSemestre,
        const std::string& tipoRamo
    ) const;

    bool editarRamoMalla(
        const std::string& idMalla,
        const std::string& idRamo,
        int numeroSemestre,
        const std::string& tipoRamo
    ) const;

    bool quitarAsignatura(
        const std::string& idMalla,
        const std::string& idRamo
    ) const;


    // ==============================================
    // PRERREQUISITOS
    // ==============================================

    std::vector<PrerrequisitoMalla>
    prerrequisitos(
        const std::string& idMalla
    ) const;

    bool crearPrerrequisito(
        const std::string& idMalla,
        const std::string& idRamo,
        const std::string& idRamoRequerido
    ) const;

    bool eliminarPrerrequisito(
        const std::string& idMalla,
        const std::string& idRamo,
        const std::string& idRamoRequerido
    ) const;


    // ==============================================
    // CREDITOS DE ASIGNATURAS
    // ==============================================

    bool definirCreditos(
        const std::string& idAsignatura,
        int creditos
    ) const;


    // ==============================================
    // FICHA ACADEMICA
    // ==============================================

    std::optional<FichaAcademica>
    ficha(
        const std::string& rut
    ) const;
};