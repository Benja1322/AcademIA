#pragma once

#include <nlohmann/json.hpp>

#include <optional>
#include <string>


// ==================================================
// REPOSITORIO DE INDICADORES INSTITUCIONALES
// ==================================================
//
// Consultas de solo lectura. Usa las mismas definiciones que
// RepositorioReportes: promedio ponderado de las notas
// registradas, tasa de aprobacion sobre aprobados mas
// reprobados y riesgo = en curso con promedio menor que 4,0.
//
// Cada estudiante se cuenta en la carrera de su trayectoria
// vigente o mas reciente (ver AlcanceCarrera).

class RepositorioIndicadores {

public:

    // "carreras" ("{1,2}") limita todos los indicadores.
    // Sin valor, se informa la institucion completa.
    nlohmann::json consultar(
        const std::optional<std::string>& carreras
    ) const;
};
