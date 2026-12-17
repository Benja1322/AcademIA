#pragma once

#include <string>
#include <vector>
#include <optional>

#include "RepositorioCatalogos.hpp"

class GestorCatalogos {

private:

    RepositorioCatalogos repo_;

public:

    // ==========================================
    // FACULTADES
    // ==========================================

    std::vector<FacultadAcademica> facultades() const;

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


    // ==========================================
    // CARRERAS
    // ==========================================

    std::vector<CarreraAcademica> carreras() const;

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


    // ==========================================
    // MALLAS CURRICULARES
    // ==========================================

    bool actualizarMalla(
        const std::string& idMalla,
        const std::string& nombre,
        int anioVigencia,
        int cantidadSemestres,
        bool estado
    ) const;


    // ==========================================
    // RAMOS DE LA MALLA CURRICULAR
    // ==========================================

    std::vector<RamoMalla> ramosMalla(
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


    // ==========================================
    // PRERREQUISITOS
    // ==========================================

    std::vector<PrerrequisitoMalla> prerrequisitos(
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


    // ==========================================
    // CREDITOS DE ASIGNATURAS
    // ==========================================

    bool definirCreditos(
        const std::string& idAsignatura,
        int creditos
    ) const;


    // ==========================================
    // FICHA ACADEMICA
    // ==========================================

    std::optional<FichaAcademica> ficha(
        const std::string& rut
    ) const;

};