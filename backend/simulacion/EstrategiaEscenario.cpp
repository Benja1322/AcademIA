#include "simulacion/EstrategiaEscenario.hpp"

#include "simulacion/MotorSimulacion.hpp"

#include <algorithm>


namespace {

    ContextoSimulacion resolverEnCurso(
        ContextoSimulacion contexto,
        SituacionRamo resultado
    ) {

        for (auto& ramo : contexto.ramos) {

            if (ramo.situacion == SituacionRamo::EN_CURSO) {
                ramo.situacion = resultado;
            }
        }

        return contexto;
    }

}


// ==================================================
// OPTIMISTA
// ==================================================

std::string EscenarioOptimista::tipo() const {
    return "optimista";
}

std::string EscenarioOptimista::nombre() const {
    return "Aprueba todo";
}

std::string EscenarioOptimista::descripcion() const {
    return
        "Aprueba las asignaturas en curso y todas las "
        "siguientes en el primer intento.";
}

ParametrosEscenario EscenarioOptimista::preparar(
    const ContextoSimulacion& contexto,
    int maxCreditos
) const {

    return {
        resolverEnCurso(contexto, SituacionRamo::APROBADO),
        maxCreditos
    };
}


// ==================================================
// EN CURSO REPROBADO
// ==================================================

std::string EscenarioEnCursoReprobado::tipo() const {
    return "en_curso_reprobado";
}

std::string EscenarioEnCursoReprobado::nombre() const {
    return "Reprueba lo que cursa";
}

std::string EscenarioEnCursoReprobado::descripcion() const {
    return
        "Reprueba las asignaturas en curso, las repite y "
        "aprueba todas las siguientes.";
}

ParametrosEscenario EscenarioEnCursoReprobado::preparar(
    const ContextoSimulacion& contexto,
    int maxCreditos
) const {

    return {
        resolverEnCurso(contexto, SituacionRamo::PENDIENTE),
        maxCreditos
    };
}


// ==================================================
// CARGA REDUCIDA
// ==================================================

std::string EscenarioCargaReducida::tipo() const {
    return "carga_reducida";
}

std::string EscenarioCargaReducida::nombre() const {
    return "Carga reducida";
}

std::string EscenarioCargaReducida::descripcion() const {
    return
        "Aprueba todo, pero inscribe cada semestre cerca de "
        "la mitad del máximo de créditos.";
}

ParametrosEscenario EscenarioCargaReducida::preparar(
    const ContextoSimulacion& contexto,
    int maxCreditos
) const {

    ParametrosEscenario parametros{
        resolverEnCurso(contexto, SituacionRamo::APROBADO),
        maxCreditos
    };

    // La mitad, pero suficiente para el ramo mas grande.
    parametros.maxCreditos = std::min(
        maxCreditos,
        std::max(
            (maxCreditos + 1) / 2,
            MotorSimulacion::creditosMaximosRamo(
                parametros.contexto
            )
        )
    );

    return parametros;
}


// ==================================================
// CATALOGO
// ==================================================

std::vector<std::unique_ptr<EstrategiaEscenario>>
CatalogoEscenarios::todos() {

    std::vector<std::unique_ptr<EstrategiaEscenario>> lista;

    lista.push_back(std::make_unique<EscenarioOptimista>());
    lista.push_back(std::make_unique<EscenarioEnCursoReprobado>());
    lista.push_back(std::make_unique<EscenarioCargaReducida>());

    return lista;
}
