#pragma once

#include <nlohmann/json.hpp>

#include <optional>
#include <string>

// ==================================================
// GESTOR DEL PORTAL DOCENTE E INDICADORES DE RIESGO
// ==================================================
//
// Consultas de solo lectura sobre academia_pruebas:
//   - dashboardDocente(): consolida KPIs, cursos activos,
//     alertas de estudiantes en riesgo y evaluaciones con
//     calificaciones pendientes para un docente.
//   - indicadoresRendimiento(): calcula indicadores de
//     rendimiento, distribucion de notas y alertas de riesgo
//     (restringido a los cursos del docente o institucional
//     para Jefatura de Carrera y Administrador).

class GestorDashboardDocente {
public:
    nlohmann::json dashboardDocente(
        const std::string& rutDocente
    ) const;

    nlohmann::json indicadoresRendimiento(
        const std::optional<std::string>& rutDocente,
        const std::optional<int>& idPeriodo,
        const std::optional<int>& idCurso
    ) const;
};
