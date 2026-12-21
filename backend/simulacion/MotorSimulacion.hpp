#pragma once

#include "simulacion/ModelosSimulacion.hpp"

#include <map>
#include <set>
#include <string>


// ==================================================
// MOTOR DE SIMULACION CURRICULAR
// ==================================================
//
// Calculo puro: no consulta la base de datos ni servicios
// externos. Aplica la misma regla de prerrequisitos que la
// inscripcion: un ramo se puede cursar cuando todos sus
// requeridos fueron aprobados en un semestre anterior.
//
// Con la oferta del primer semestre, ese semestre solo incluye
// los ramos que tienen curso; desde el segundo se supone que
// se dictan todos.

class MotorSimulacion {

public:

    // Disponibilidad de un ramo: "aprobado", "en_curso",
    // "disponible", "condicionado" (depende solamente de
    // ramos en curso) o "bloqueado".
    static std::map<int, std::string> disponibilidad(
        const ContextoSimulacion& contexto
    );

    // Distribuir los ramos pendientes en semestres futuros.
    static ProyeccionCurricular proyectar(
        const ParametrosEscenario& parametros
    );

    // Igual que la anterior, limitando el primer semestre a
    // los ramos de la oferta (std::nullopt: sin limite).
    static ProyeccionCurricular proyectar(
        const ParametrosEscenario& parametros,
        const OfertaPrimerSemestre& oferta
    );

    // Mayor cantidad de creditos que la malla ubica en un
    // mismo semestre.
    static int creditosMaximosSemestre(
        const ContextoSimulacion& contexto
    );

    // Creditos del ramo pendiente mas grande.
    static int creditosMaximosRamo(
        const ContextoSimulacion& contexto
    );

private:

    // Ramos encadenados que dependen de cada ramo.
    static std::map<int, int> largoCadenas(
        const ContextoSimulacion& contexto
    );

    static bool requisitosCumplidos(
        const RamoSimulado& ramo,
        const std::set<int>& aprobados
    );
};
