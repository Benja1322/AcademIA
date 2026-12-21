#pragma once

#include "simulacion/ModelosSimulacion.hpp"

#include <optional>
#include <string>


// Consultas de solo lectura para la simulacion curricular.
class RepositorioSimulacion {

public:

    // Devuelve std::nullopt si el estudiante no existe
    // o no tiene una trayectoria abierta.
    std::optional<ContextoSimulacion> obtenerContexto(
        const std::string& rutEstudiante
    ) const;

    // Primer periodo que comienza despues de hoy, con las
    // asignaturas de la malla que tienen un curso abierto.
    // std::nullopt si no hay un periodo futuro registrado.
    std::optional<OfertaPeriodo> obtenerOfertaSiguiente(
        int idMalla
    ) const;
};
