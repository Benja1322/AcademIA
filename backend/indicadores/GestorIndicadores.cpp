#include "indicadores/GestorIndicadores.hpp"

#include "seguridad_academica/PoliticaAlcanceCarrera.hpp"

#include <cmath>


using Json = nlohmann::json;


Json GestorIndicadores::consultar(
    const AlcanceCarrera& alcance
) const {

    Json datos =
        repositorio_.consultar(alcance.parametroCarreras());

    datos["alcance"] =
        alcance.limitado() ? "carrera" : "institucional";

    // ------------------------------------------
    // ESTUDIANTES SIN MALLA
    // ------------------------------------------
    //
    // Un estudiante sin malla no tiene carrera, y PostgreSQL no
    // permite inscribirlo sin una trayectoria activa: con
    // alcance, la cifra solo cuenta datos anteriores a esa regla
    // y normalmente es 0. Por eso al jefe se le informa ademas
    // cuantos esperan malla en la institucion, siempre que la
    // politica ya le permita verlos en la lista de estudiantes.

    auto& totales = datos["totales"];

    const bool informarInstitucion =
        alcance.limitado() &&
        PoliticaAlcanceCarrera::vigente().estudiantesSinMalla;

    if (!informarInstitucion) {
        totales.erase("estudiantes_sin_malla_institucion");
    }

    // Definiciones que la interfaz muestra junto a las cifras.
    datos["criterios"] = {
        {
            "estudiantes_sin_malla",
            !alcance.limitado()
                ? "Estudiantes activos de toda la institución "
                  "sin malla asignada."
                : "Estudiantes activos sin malla asignada que "
                  "tienen inscripciones en asignaturas de las "
                  "mallas de la carrera. Sin malla no se puede "
                  "inscribir, así que normalmente es 0." +
                  std::string(informarInstitucion
                      ? " Los que esperan malla en toda la "
                        "institución se informan aparte."
                      : "")
        }
    };

    // ------------------------------------------
    // RIESGO ACADEMICO
    // ------------------------------------------
    //
    // Se calcula con las notas registradas. Las predicciones
    // del servicio de IA no se guardan en la base de datos y
    // se consultan por inscripcion.

    auto& rendimiento = datos["rendimiento"];

    const int enCurso = rendimiento.value("en_curso", 0);
    const int enRiesgo = rendimiento.value("en_riesgo", 0);

    const int sinNotas =
        rendimiento.value("en_curso_sin_notas", 0);

    const int conNotas = enCurso - sinNotas;

    datos["riesgo"] = {
        {"en_curso", enCurso},
        {"con_notas", conNotas},
        {"sin_notas", sinNotas},
        {"en_riesgo", enRiesgo},
        {
            "porcentaje",
            conNotas > 0
                ? Json(
                      std::round(1000.0 * enRiesgo / conNotas) /
                      10.0
                  )
                : Json(nullptr)
        },
        {
            "criterio",
            "Inscripciones en curso con promedio ponderado "
            "menor que 4,0, sobre las que ya tienen notas."
        }
    };

    return datos;
}
