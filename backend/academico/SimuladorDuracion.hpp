#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

// ==================================================
// PARAMETROS DE SIMULACION DE DURACION ACADEMICA
// ==================================================

struct ParametrosSimulacionDuracion {
    int maxCreditosSemestre = 30;
    int maxRamosSemestre = 6;
    int reprobacionesPeorCaso = 1;
    std::string modoEnCursoPeor = "riesgo";
    std::vector<std::string> ramosReprobadosSimulados;
};

// ==================================================
// SIMULADOR DE DURACION Y ALERTAS CONSOLIDADAS
// ==================================================
//
// Proyecta la duracion academica desde la duracion real
// (nominal) de la carrera hasta los escenarios de atraso
// por reprobacion de asignaturas, respetando el grafo real
// de prerrequisitos almacenado en PostgreSQL.
//
// Ademas consolida el dashboard personal y las alertas
// preventivas del estudiante (sin exponer ejecucion de IA).

class SimuladorDuracion {
public:
    nlohmann::json simularDuracion(
        const std::string& rutEstudiante,
        const ParametrosSimulacionDuracion& parametros = {}
    ) const;

    nlohmann::json dashboardYAlertas(
        const std::string& rutEstudiante
    ) const;
};
