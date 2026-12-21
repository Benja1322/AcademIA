#pragma once

#include "simulacion/ModelosSimulacion.hpp"
#include "simulacion/RepositorioSimulacion.hpp"

#include <nlohmann/json.hpp>

#include <optional>
#include <set>
#include <string>


// ==================================================
// SERVICIO DE SIMULACION CURRICULAR
// ==================================================
//
// Las simulaciones no se guardan ni modifican datos. Todo lo
// que no esta en la base de datos se informa en "supuestos"
// o "advertencias", nunca se completa con valores inventados.

class GestorSimulacion {

public:

    static constexpr int CREDITOS_MINIMOS = 1;
    static constexpr int CREDITOS_MAXIMOS = 100;

    // Situacion de cada ramo de la malla del estudiante.
    nlohmann::json consultarMalla(
        const std::string& rutEstudiante
    ) const;

    // Semestres restantes en cada escenario. Sin maxCreditos
    // se usa el semestre con mas creditos de la malla.
    nlohmann::json proyectar(
        const std::string& rutEstudiante,
        const std::optional<int>& maxCreditos,
        const std::optional<std::string>& tipoEscenario
    ) const;

private:

    RepositorioSimulacion repositorio_;

    ContextoSimulacion cargar(
        const std::string& rutEstudiante
    ) const;

    static nlohmann::json advertencias(
        const ContextoSimulacion& contexto
    );

    static nlohmann::json resumirMalla(
        const ContextoSimulacion& contexto
    );

    // SIMULACION_OFERTA_PERIODO (por defecto, true).
    static bool usarOfertaPeriodo();

    // Oferta que se aplica al primer semestre proyectado.
    // Completa "oferta" (fuente y motivo para la interfaz) y
    // devuelve los ramos con curso, o std::nullopt si se debe
    // suponer que se dictan todos.
    OfertaPrimerSemestre evaluarOferta(
        const ContextoSimulacion& contexto,
        nlohmann::json& oferta,
        nlohmann::json& supuestos,
        nlohmann::json& avisos
    ) const;
};
