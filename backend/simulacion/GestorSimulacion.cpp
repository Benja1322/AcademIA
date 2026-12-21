#include "simulacion/GestorSimulacion.hpp"

#include "config/Entorno.h"
#include "dominio/Excepciones.h"
#include "simulacion/EstrategiaEscenario.hpp"
#include "simulacion/MotorSimulacion.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <vector>


using Json = nlohmann::json;


// ==================================================
// CARGA DEL CONTEXTO
// ==================================================

ContextoSimulacion GestorSimulacion::cargar(
    const std::string& rutEstudiante
) const {

    auto contexto =
        repositorio_.obtenerContexto(rutEstudiante);

    if (!contexto) {

        throw Conflicto(
            "El estudiante no tiene una malla curricular "
            "vigente para simular."
        );
    }

    if (contexto->ramos.empty()) {

        throw Conflicto(
            "La malla curricular del estudiante no tiene "
            "asignaturas registradas."
        );
    }

    return *contexto;
}


// ==================================================
// ADVERTENCIAS SOBRE LOS DATOS
// ==================================================

Json GestorSimulacion::advertencias(
    const ContextoSimulacion& contexto
) {

    Json lista = Json::array();

    std::set<int> semestres;

    for (const auto& ramo : contexto.ramos) {
        semestres.insert(ramo.numeroSemestre);
    }

    const int conRamos = static_cast<int>(semestres.size());

    if (conRamos < contexto.cantidadSemestres) {

        lista.push_back(
            "La malla declara " +
            std::to_string(contexto.cantidadSemestres) +
            " semestres, pero solo " +
            std::to_string(conRamos) +
            " tienen asignaturas registradas. La proyección "
            "no incluye las asignaturas que faltan y puede "
            "subestimar el tiempo restante."
        );
    }

    if (contexto.estadoTrayectoria != "Activo") {

        lista.push_back(
            "La trayectoria está en estado " +
            contexto.estadoTrayectoria +
            ". Para inscribir asignaturas debe estar activa."
        );
    }

    return lista;
}


Json GestorSimulacion::resumirMalla(
    const ContextoSimulacion& contexto
) {

    return {
        {"id_malla", contexto.idMalla},
        {"nombre", contexto.nombreMalla},
        {"nombre_carrera", contexto.nombreCarrera},
        {"cantidad_semestres", contexto.cantidadSemestres},
        {"estado_trayectoria", contexto.estadoTrayectoria}
    };
}


// ==================================================
// OFERTA DEL PERIODO SIGUIENTE
// ==================================================

bool GestorSimulacion::usarOfertaPeriodo() {

    std::string valor =
        Entorno::obtener("SIMULACION_OFERTA_PERIODO", "true");

    std::transform(
        valor.begin(),
        valor.end(),
        valor.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return !(valor == "false" || valor == "0" || valor == "no");
}


OfertaPrimerSemestre GestorSimulacion::evaluarOferta(
    const ContextoSimulacion& contexto,
    Json& oferta,
    Json& supuestos,
    Json& avisos
) const {

    const std::string supuestoGeneral =
        "Todas las asignaturas se dictan todos los semestres: "
        "AcademIA no registra en cuál se ofrece cada una.";

    oferta = {
        {"fuente", "supuesto"},
        {"id_periodo", nullptr},
        {"periodo", nullptr},
        {"asignaturas_ofertadas", nullptr},
        {"motivo", nullptr}
    };

    if (!usarOfertaPeriodo()) {

        oferta["motivo"] =
            "La consulta de la oferta por período está "
            "deshabilitada en la configuración del servidor.";

        supuestos.push_back(supuestoGeneral);

        return std::nullopt;
    }

    std::optional<OfertaPeriodo> registrada;

    try {

        registrada =
            repositorio_.obtenerOfertaSiguiente(contexto.idMalla);

    } catch (const std::exception&) {

        // La oferta es un complemento: si falla la consulta,
        // la simulacion continua con el supuesto general.
        oferta["motivo"] =
            "No fue posible consultar la oferta del próximo "
            "período.";

        supuestos.push_back(supuestoGeneral);
        avisos.push_back(
            "No fue posible consultar los cursos del próximo "
            "período. Se supone que todas las asignaturas se "
            "dictan."
        );

        return std::nullopt;
    }

    if (!registrada) {

        oferta["motivo"] =
            "No hay un período académico futuro registrado.";

        supuestos.push_back(supuestoGeneral);

        return std::nullopt;
    }

    const std::string periodo =
        registrada->fechaInicio.substr(0, 4) + "-" +
        std::to_string(registrada->semestre);

    oferta["id_periodo"] = registrada->idPeriodo;
    oferta["periodo"] = periodo;
    oferta["asignaturas_ofertadas"] =
        registrada->asignaturas.size();

    // Un periodo sin cursos de la malla suele indicar que la
    // programacion aun no se carga: no se interpreta como que
    // no se dicta nada.
    if (registrada->asignaturas.empty()) {

        oferta["motivo"] = registrada->cursosRegistrados == 0
            ? "El período " + periodo + " aún no tiene cursos "
              "registrados."
            : "El período " + periodo + " aún no tiene cursos "
              "de las asignaturas de esta malla.";

        supuestos.push_back(supuestoGeneral);

        avisos.push_back(
            oferta["motivo"].get<std::string>() +
            " La proyección supone que todas las asignaturas "
            "se dictan."
        );

        return std::nullopt;
    }

    std::set<int> ramos;

    for (const auto& ramo : contexto.ramos) {

        if (registrada->asignaturas.count(ramo.idAsignatura)) {
            ramos.insert(ramo.idRamo);
        }
    }

    oferta["fuente"] = "periodo";

    supuestos.push_back(
        "El primer semestre proyectado usa los cursos "
        "registrados para el período " + periodo + ". Desde "
        "el segundo se supone que todas las asignaturas se "
        "dictan."
    );

    avisos.push_back(
        "La oferta del período " + periodo + " puede estar "
        "incompleta si todavía se están creando cursos."
    );

    return ramos;
}


// ==================================================
// SITUACION ACTUAL DE LA MALLA
// ==================================================

Json GestorSimulacion::consultarMalla(
    const std::string& rutEstudiante
) const {

    const ContextoSimulacion contexto = cargar(rutEstudiante);

    const auto estados =
        MotorSimulacion::disponibilidad(contexto);

    std::map<int, std::vector<int>> desbloquea;

    for (const auto& ramo : contexto.ramos) {
        for (const int requerido : ramo.requisitos) {
            desbloquea[requerido].push_back(ramo.idRamo);
        }
    }

    std::map<std::string, int> conteo;

    int creditosTotales = 0;
    int creditosAprobados = 0;

    Json ramos = Json::array();

    for (const auto& ramo : contexto.ramos) {

        const std::string& estado = estados.at(ramo.idRamo);

        ++conteo[estado];

        creditosTotales += ramo.creditos;

        if (ramo.situacion == SituacionRamo::APROBADO) {
            creditosAprobados += ramo.creditos;
        }

        ramos.push_back({
            {"id_ramo", ramo.idRamo},
            {"id_asignatura", ramo.idAsignatura},
            {"nombre", ramo.nombre},
            {"creditos", ramo.creditos},
            {"numero_semestre", ramo.numeroSemestre},
            {"tipo_ramo", ramo.tipoRamo},
            {"estado", estado},
            {"reprobaciones", ramo.reprobaciones},
            {"requisitos", ramo.requisitos},
            {"desbloquea", desbloquea[ramo.idRamo]}
        });
    }

    // Sin creditos registrados no hay avance que informar.
    const Json avance = creditosTotales > 0
        ? Json(std::round(
              1000.0 * creditosAprobados / creditosTotales
          ) / 10.0)
        : Json(nullptr);

    return {
        {"malla", resumirMalla(contexto)},
        {
            "resumen",
            {
                {"total", contexto.ramos.size()},
                {"aprobados", conteo["aprobado"]},
                {"en_curso", conteo["en_curso"]},
                {"disponibles", conteo["disponible"]},
                {"condicionados", conteo["condicionado"]},
                {"bloqueados", conteo["bloqueado"]},
                {"creditos_aprobados", creditosAprobados},
                {"creditos_totales", creditosTotales},
                {"porcentaje_avance", avance}
            }
        },
        {"ramos", ramos},
        {"advertencias", advertencias(contexto)}
    };
}


// ==================================================
// PROYECCION DE ESCENARIOS
// ==================================================

Json GestorSimulacion::proyectar(
    const std::string& rutEstudiante,
    const std::optional<int>& maxCreditos,
    const std::optional<std::string>& tipoEscenario
) const {

    if (
        maxCreditos &&
        (
            *maxCreditos < CREDITOS_MINIMOS ||
            *maxCreditos > CREDITOS_MAXIMOS
        )
    ) {

        throw DatosInvalidos(
            "El máximo de créditos debe estar entre " +
            std::to_string(CREDITOS_MINIMOS) + " y " +
            std::to_string(CREDITOS_MAXIMOS) + "."
        );
    }

    auto estrategias = CatalogoEscenarios::todos();

    if (tipoEscenario) {

        std::erase_if(
            estrategias,
            [&](const auto& estrategia) {
                return estrategia->tipo() != *tipoEscenario;
            }
        );

        if (estrategias.empty()) {
            throw DatosInvalidos(
                "El escenario indicado no existe."
            );
        }
    }

    const ContextoSimulacion contexto = cargar(rutEstudiante);

    Json oferta;
    Json supuestosOferta = Json::array();
    Json avisosOferta = Json::array();

    const auto ofertaRamos = evaluarOferta(
        contexto, oferta, supuestosOferta, avisosOferta
    );

    const int tope = maxCreditos.value_or(
        MotorSimulacion::creditosMaximosSemestre(contexto)
    );

    std::map<int, const RamoSimulado*> porId;
    bool tieneEnCurso = false;

    for (const auto& ramo : contexto.ramos) {

        porId[ramo.idRamo] = &ramo;

        tieneEnCurso = tieneEnCurso ||
            ramo.situacion == SituacionRamo::EN_CURSO;
    }

    const auto describir = [&](int idRamo) -> Json {

        const auto& ramo = *porId.at(idRamo);

        return {
            {"id_ramo", ramo.idRamo},
            {"id_asignatura", ramo.idAsignatura},
            {"nombre", ramo.nombre},
            {"creditos", ramo.creditos},
            {"numero_semestre", ramo.numeroSemestre}
        };
    };

    // ------------------------------------------
    // ESCENARIOS
    // ------------------------------------------

    Json escenarios = Json::array();

    for (const auto& estrategia : estrategias) {

        const auto parametros =
            estrategia->preparar(contexto, tope);

        const auto proyeccion =
            MotorSimulacion::proyectar(parametros, ofertaRamos);

        Json plan = Json::array();

        for (const auto& semestre : proyeccion.plan) {

            Json ramos = Json::array();

            for (const int idRamo : semestre.ramos) {
                ramos.push_back(describir(idRamo));
            }

            plan.push_back({
                {"semestre", semestre.semestre},
                {"creditos", semestre.creditos},
                {"ramos", ramos}
            });
        }

        Json bloqueados = Json::array();

        for (const auto& bloqueado : proyeccion.bloqueados) {

            Json ramo = describir(bloqueado.idRamo);
            ramo["motivo"] = bloqueado.motivo;

            bloqueados.push_back(ramo);
        }

        Json postergados = Json::array();

        for (const int idRamo : proyeccion.postergadosPorOferta) {
            postergados.push_back(describir(idRamo));
        }

        escenarios.push_back({
            {"tipo", estrategia->tipo()},
            {"nombre", estrategia->nombre()},
            {"descripcion", estrategia->descripcion()},
            {"max_creditos", parametros.maxCreditos},
            {"completa", proyeccion.completa()},

            // Nulo cuando la malla no se puede terminar
            // con las condiciones del escenario.
            {
                "semestres_restantes",
                proyeccion.completa()
                    ? Json(proyeccion.plan.size())
                    : Json(nullptr)
            },
            {"plan", plan},
            {"bloqueados", bloqueados},
            {"postergados_por_oferta", postergados}
        });
    }

    // ------------------------------------------
    // SUPUESTOS DECLARADOS
    // ------------------------------------------

    Json supuestos = Json::array();

    supuestos.push_back(
        maxCreditos
            ? "Se inscriben como máximo " +
              std::to_string(tope) +
              " créditos por semestre, según lo indicado."
            : "AcademIA no registra un máximo de créditos por "
              "semestre. Se usan " + std::to_string(tope) +
              ", los del semestre con más créditos de la malla."
    );

    for (const auto& supuesto : supuestosOferta) {
        supuestos.push_back(supuesto);
    }

    supuestos.push_back(
        "Los semestres restantes se cuentan desde el "
        "siguiente y no incluyen el actual."
    );

    supuestos.push_back(
        "El plan prioriza las asignaturas que destraban otras. "
        "Es una estimación y no reemplaza la inscripción "
        "oficial."
    );

    Json avisos = advertencias(contexto);

    for (const auto& aviso : avisosOferta) {
        avisos.push_back(aviso);
    }

    if (!tieneEnCurso) {

        avisos.push_back(
            "No hay asignaturas en curso, por lo que aprobar o "
            "reprobar lo que cursa da el mismo resultado."
        );
    }

    return {
        {"malla", resumirMalla(contexto)},
        {"max_creditos", tope},
        {"escenarios", escenarios},
        {"supuestos", supuestos},
        {"advertencias", avisos},
        {"oferta", oferta}
    };
}
