#include "simulacion/MotorSimulacion.hpp"

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>


// ==================================================
// REGLAS BASICAS
// ==================================================

bool MotorSimulacion::requisitosCumplidos(
    const RamoSimulado& ramo,
    const std::set<int>& aprobados
) {

    return std::all_of(
        ramo.requisitos.begin(),
        ramo.requisitos.end(),
        [&](int requerido) {
            return aprobados.count(requerido) > 0;
        }
    );
}


int MotorSimulacion::creditosMaximosSemestre(
    const ContextoSimulacion& contexto
) {

    std::map<int, int> porSemestre;

    int maximo = 0;

    for (const auto& ramo : contexto.ramos) {

        int& creditos = porSemestre[ramo.numeroSemestre];

        creditos += ramo.creditos;
        maximo = std::max(maximo, creditos);
    }

    return maximo;
}


int MotorSimulacion::creditosMaximosRamo(
    const ContextoSimulacion& contexto
) {

    int maximo = 0;

    for (const auto& ramo : contexto.ramos) {

        if (ramo.situacion != SituacionRamo::APROBADO) {
            maximo = std::max(maximo, ramo.creditos);
        }
    }

    return maximo;
}


// ==================================================
// DISPONIBILIDAD ACTUAL
// ==================================================

std::map<int, std::string> MotorSimulacion::disponibilidad(
    const ContextoSimulacion& contexto
) {

    std::set<int> aprobados;
    std::set<int> previstos;

    for (const auto& ramo : contexto.ramos) {

        if (ramo.situacion == SituacionRamo::APROBADO) {
            aprobados.insert(ramo.idRamo);
        }

        if (ramo.situacion != SituacionRamo::PENDIENTE) {
            previstos.insert(ramo.idRamo);
        }
    }

    std::map<int, std::string> estados;

    for (const auto& ramo : contexto.ramos) {

        std::string estado = "bloqueado";

        if (ramo.situacion == SituacionRamo::APROBADO) {
            estado = "aprobado";
        } else if (ramo.situacion == SituacionRamo::EN_CURSO) {
            estado = "en_curso";
        } else if (requisitosCumplidos(ramo, aprobados)) {
            estado = "disponible";
        } else if (requisitosCumplidos(ramo, previstos)) {
            estado = "condicionado";
        }

        estados[ramo.idRamo] = estado;
    }

    return estados;
}


// ==================================================
// CADENAS DE DEPENDENCIA
// ==================================================

std::map<int, int> MotorSimulacion::largoCadenas(
    const ContextoSimulacion& contexto
) {

    std::map<int, std::vector<int>> dependientes;

    for (const auto& ramo : contexto.ramos) {
        for (const int requerido : ramo.requisitos) {
            dependientes[requerido].push_back(ramo.idRamo);
        }
    }

    std::map<int, int> largos;

    // Evita la recursion infinita si los datos tienen ciclos.
    std::set<int> enRevision;

    const std::function<int(int)> calcular =
        [&](int idRamo) -> int {

            const auto conocido = largos.find(idRamo);

            if (conocido != largos.end()) {
                return conocido->second;
            }

            if (!enRevision.insert(idRamo).second) {
                return 0;
            }

            int largo = 0;

            for (const int siguiente : dependientes[idRamo]) {
                largo = std::max(largo, 1 + calcular(siguiente));
            }

            enRevision.erase(idRamo);
            largos[idRamo] = largo;

            return largo;
        };

    for (const auto& ramo : contexto.ramos) {
        calcular(ramo.idRamo);
    }

    return largos;
}


// ==================================================
// PROYECCION
// ==================================================

ProyeccionCurricular MotorSimulacion::proyectar(
    const ParametrosEscenario& parametros
) {

    return proyectar(parametros, std::nullopt);
}


ProyeccionCurricular MotorSimulacion::proyectar(
    const ParametrosEscenario& parametros,
    const OfertaPrimerSemestre& oferta
) {

    const auto& contexto = parametros.contexto;

    ProyeccionCurricular proyeccion;

    std::set<int> aprobados;
    std::vector<const RamoSimulado*> pendientes;

    for (const auto& ramo : contexto.ramos) {

        if (ramo.situacion == SituacionRamo::APROBADO) {

            aprobados.insert(ramo.idRamo);

        } else if (ramo.creditos > parametros.maxCreditos) {

            proyeccion.bloqueados.push_back({
                ramo.idRamo,
                "Supera el máximo de créditos por semestre."
            });

        } else {

            pendientes.push_back(&ramo);
        }
    }

    // Primero lo que destraba mas ramos y luego
    // el orden sugerido por la malla.
    const auto cadenas = largoCadenas(contexto);

    std::stable_sort(
        pendientes.begin(),
        pendientes.end(),
        [&](const RamoSimulado* a, const RamoSimulado* b) {

            const int cadenaA = cadenas.at(a->idRamo);
            const int cadenaB = cadenas.at(b->idRamo);

            return cadenaA != cadenaB
                ? cadenaA > cadenaB
                : a->numeroSemestre < b->numeroSemestre;
        }
    );

    while (!pendientes.empty()) {

        SemestreProyectado semestre;

        semestre.semestre =
            static_cast<int>(proyeccion.plan.size()) + 1;

        std::vector<const RamoSimulado*> restantes;

        // La oferta registrada solo se conoce para el
        // semestre siguiente; despues se supone completa.
        const bool conOferta =
            semestre.semestre == 1 && oferta.has_value();

        for (const auto* ramo : pendientes) {

            if (
                conOferta &&
                oferta->count(ramo->idRamo) == 0
            ) {

                if (requisitosCumplidos(*ramo, aprobados)) {
                    proyeccion.postergadosPorOferta.push_back(
                        ramo->idRamo
                    );
                }

                restantes.push_back(ramo);

                continue;
            }

            if (
                requisitosCumplidos(*ramo, aprobados) &&
                semestre.creditos + ramo->creditos <=
                    parametros.maxCreditos
            ) {

                semestre.creditos += ramo->creditos;
                semestre.ramos.push_back(ramo->idRamo);

            } else {

                restantes.push_back(ramo);
            }
        }

        // Lo que podia cursar no se dicta el proximo periodo:
        // ese semestre queda vacio y se sigue proyectando.
        if (
            semestre.ramos.empty() &&
            !proyeccion.postergadosPorOferta.empty() &&
            conOferta
        ) {

            proyeccion.plan.push_back(std::move(semestre));
            pendientes = std::move(restantes);

            continue;
        }

        // Ningun ramo se puede cursar: lo que queda depende
        // de un ramo bloqueado o de un ciclo.
        if (semestre.ramos.empty()) {

            for (const auto* ramo : restantes) {

                proyeccion.bloqueados.push_back({
                    ramo->idRamo,
                    "Sus prerrequisitos no se pueden cumplir "
                    "en este escenario."
                });
            }

            break;
        }

        aprobados.insert(
            semestre.ramos.begin(),
            semestre.ramos.end()
        );

        proyeccion.plan.push_back(std::move(semestre));
        pendientes = std::move(restantes);
    }

    return proyeccion;
}
