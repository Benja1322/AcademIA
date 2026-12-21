#pragma once

#include <string>
#include <vector>
#include <ctime>
#include <cstddef>
#include <memory>
#include <optional>

#include "../modelos/Estudiante.hpp"

struct FiltrosEstudiante {
    std::string rut;
    std::string nombres;
    std::string apellidoPaterno;
    std::string apellidoMaterno;
    std::string estado;
    std::string carrera;

    // Carreras visibles como arreglo ("{1,2}"). Lo fija el
    // controlador con AlcanceCarrera; nunca la peticion HTTP.
    std::optional<std::string> alcanceCarreras = std::nullopt;
};

struct HistorialEstado {
    std::string rutEstudiante;
    std::string estadoAnterior;
    std::string estadoNuevo;
    std::string motivo;
    std::string usuarioResponsable;
    std::time_t fechaCambio = 0;
};

class RepositorioEstudiantes;

class GestorEstudiantes {
private:

    std::shared_ptr<RepositorioEstudiantes> repositorio_;

    bool existeRut(
        const std::string& rut
    ) const;

    bool existeCorreo(
        const std::string& correo,
        const std::string& rutExcluir = ""
    ) const;

public:

    GestorEstudiantes();

    explicit GestorEstudiantes(
        std::shared_ptr<RepositorioEstudiantes> repositorio
    );

    bool registrarEstudiante(
        const DatosEstudiante& datos
    );

    std::optional<Estudiante> obtenerEstudiante(
        const std::string& rut
    ) const;

    std::vector<Estudiante> buscarEstudiantes(
        const std::string& criterio
    ) const;

    std::vector<Estudiante> buscarEstudiantes(
        const FiltrosEstudiante& filtros,
        std::size_t pagina = 1
    ) const;

    bool editarEstudiante(
        const std::string& rut,
        const DatosEstudiante& nuevosDatos
    );

    bool cambiarEstado(
        const std::string& rut,
        bool nuevoEstado,
        const std::string& motivo,
        const std::string& idUsuarioResponsable
    );

    std::vector<HistorialEstado> consultarHistorial(
        const std::string& rut
    ) const;
};