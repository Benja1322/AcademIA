#include "academico/SimuladorDuracion.hpp"

#include "db/BaseDatos.h"
#include "dominio/Excepciones.h"
#include "util/ValidadorRut.hpp"

#include <pqxx/pqxx>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Json = nlohmann::json;

struct RamoInfo {
    int idRamo = 0;
    std::string idAsignatura;
    std::string nombre;
    int numeroSemestre = 0;
    std::string tipoRamo;
    int creditos = 0;
};

struct InscripcionInfo {
    int idInscripcion = 0;
    int idCurso = 0;
    int paralelo = 0;
    bool cursoActivo = false;
    std::string idAsignatura;
    std::string nombreAsignatura;
    int creditos = 0;
    int idPeriodo = 0;
    std::string fechaInicioPeriodo;
    int semestrePeriodo = 0;
    std::string nombreDocente;
    int intentosPrevios = 0;
    std::string fechaInscripcion;
    std::optional<std::string> fechaRetiro;
    std::string estadoInscripcion;
    std::optional<double> promedio;
    double ponderacionEvaluada = 0.0;
    int evaluacionesCalificadas = 0;
};

struct ContextoCurricular {
    std::string rut;
    std::string nombreCompleto;
    std::string correoInstitucional;
    bool estudianteActivo = true;

    std::optional<int> idMalla;
    std::string nombreMalla;
    int anioVigencia = 0;
    int cantidadSemestres = 0;
    std::string estadoTrayectoria;
    std::string fechaIngreso;
    std::string nombreCarrera;
    std::string nombreFacultad;

    std::vector<RamoInfo> ramosMalla;
    std::vector<std::pair<int, int>> prerrequisitos; // (id_ramo, id_ramo_requerido)
    std::vector<InscripcionInfo> inscripciones;
};

std::string mayusculasAscii(std::string texto) {
    std::transform(
        texto.begin(),
        texto.end(),
        texto.begin(),
        [](unsigned char c) {
            if (c >= 'a' && c <= 'z') {
                return static_cast<char>(c - 'a' + 'A');
            }
            return static_cast<char>(c);
        }
    );
    return texto;
}

std::string recortar(const std::string& texto) {
    const auto inicio = texto.find_first_not_of(" \t\r\n");
    if (inicio == std::string::npos) {
        return "";
    }
    const auto fin = texto.find_last_not_of(" \t\r\n");
    return texto.substr(inicio, fin - inicio + 1);
}

double redondear1(double valor) {
    return std::round(valor * 10.0) / 10.0;
}

double redondear2(double valor) {
    return std::round(valor * 100.0) / 100.0;
}

std::string textoPeriodo(const std::string& fechaInicio, int semestre) {
    const std::string anio = fechaInicio.size() >= 4 ? fechaInicio.substr(0, 4) : "";
    if (!anio.empty() && semestre > 0) {
        return anio + "-" + std::to_string(semestre);
    }
    if (!anio.empty()) {
        return anio;
    }
    if (semestre > 0) {
        return "Semestre " + std::to_string(semestre);
    }
    return "-";
}

std::pair<int, int> periodoActualCalendario() {
    const std::time_t ahora = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &ahora);
#else
    localtime_r(&ahora, &local);
#endif
    const int anio = local.tm_year + 1900;
    const int sem = (local.tm_mon < 6) ? 1 : 2;
    return {anio, sem};
}

std::string calcularEgresoEstimado(int semestresRestantes) {
    if (semestresRestantes <= 0) {
        return "Egresado";
    }
    const auto [anioActual, semActual] = periodoActualCalendario();
    const int indiceBase = anioActual * 2 + (semActual - 1);
    const int indiceFin = indiceBase + (semestresRestantes - 1);
    const int anioFin = indiceFin / 2;
    const int semFin = (indiceFin % 2) + 1;
    return std::to_string(anioFin) + "-" + std::to_string(semFin);
}

// ==================================================
// CARGA DE CONTEXTO DESDE POSTGRESQL (SOLO LECTURA)
// ==================================================

ContextoCurricular cargarContexto(const std::string& rutCrudo) {
    const std::string rut = ValidadorRut::normalizar(recortar(rutCrudo));
    if (!ValidadorRut::validar(rut)) {
        throw std::invalid_argument("El RUT del estudiante no es valido.");
    }

    BaseDatos bd;
    auto conexion = bd.conectar();
    pqxx::read_transaction tx(conexion);

    const auto filasEst = tx.exec(
        R"SQL(
            SELECT
                e.rut,
                CONCAT_WS(' ', e.nombres, e.apellido_paterno, e.apellido_materno) AS nombre_completo,
                e.correo_institucional,
                e.estado AS estudiante_activo,
                em.fecha_ingreso::text AS fecha_ingreso,
                em.estado AS estado_trayectoria,
                m.id_malla,
                m.nombre AS nombre_malla,
                m.anio_vigencia,
                m.cantidad_semestres,
                c.nombre AS nombre_carrera,
                f.nombre AS nombre_facultad
            FROM academia.estudiante e
            LEFT JOIN academia.estudiante_malla em
                ON em.rut_estudiante = e.rut
               AND em.fecha_termino IS NULL
            LEFT JOIN academia.malla_curricular m
                ON m.id_malla = em.id_malla
            LEFT JOIN academia.carrera c
                ON c.id_carrera = m.id_carrera
            LEFT JOIN academia.facultad f
                ON f.id_facultad = c.id_facultad
            WHERE e.rut = $1
            LIMIT 1
        )SQL",
        pqxx::params{rut}
    );

    if (filasEst.empty()) {
        throw NoEncontrado("No se encontro un estudiante con el RUT indicado.");
    }

    ContextoCurricular ctx;
    const auto& f0 = filasEst[0];
    ctx.rut = BaseDatos::texto(f0["rut"]);
    ctx.nombreCompleto = BaseDatos::texto(f0["nombre_completo"]);
    ctx.correoInstitucional = BaseDatos::texto(f0["correo_institucional"]);
    ctx.estudianteActivo = !f0["estudiante_activo"].is_null() && f0["estudiante_activo"].as<bool>();
    ctx.fechaIngreso = BaseDatos::texto(f0["fecha_ingreso"]);
    ctx.estadoTrayectoria = BaseDatos::texto(f0["estado_trayectoria"]);
    ctx.nombreMalla = BaseDatos::texto(f0["nombre_malla"]);
    ctx.nombreCarrera = BaseDatos::texto(f0["nombre_carrera"]);
    ctx.nombreFacultad = BaseDatos::texto(f0["nombre_facultad"]);

    if (!f0["id_malla"].is_null()) {
        ctx.idMalla = f0["id_malla"].as<int>();
    }
    if (!f0["anio_vigencia"].is_null()) {
        ctx.anioVigencia = f0["anio_vigencia"].as<int>();
    }
    if (!f0["cantidad_semestres"].is_null()) {
        ctx.cantidadSemestres = f0["cantidad_semestres"].as<int>();
    }

    if (ctx.idMalla.has_value()) {
        const auto filasRamos = tx.exec(
            R"SQL(
                SELECT
                    rm.id_ramo,
                    rm.id_asignatura,
                    a.nombre,
                    rm.numero_semestre,
                    rm.tipo_ramo,
                    a.creditos
                FROM academia.ramo_malla rm
                JOIN academia.asignatura a
                    ON a.id_asignatura = rm.id_asignatura
                WHERE rm.id_malla = $1::integer
                ORDER BY rm.numero_semestre, a.nombre, rm.id_ramo
            )SQL",
            pqxx::params{*ctx.idMalla}
        );

        for (const auto& fila : filasRamos) {
            RamoInfo r;
            r.idRamo = fila["id_ramo"].as<int>();
            r.idAsignatura = BaseDatos::texto(fila["id_asignatura"]);
            r.nombre = BaseDatos::texto(fila["nombre"]);
            r.numeroSemestre = fila["numero_semestre"].as<int>();
            r.tipoRamo = BaseDatos::texto(fila["tipo_ramo"]);
            r.creditos = fila["creditos"].as<int>();
            ctx.ramosMalla.push_back(std::move(r));
        }

        const auto filasPre = tx.exec(
            R"SQL(
                SELECT
                    p.id_ramo,
                    p.id_ramo_requerido
                FROM academia.prerrequisito p
                JOIN academia.ramo_malla rm
                    ON rm.id_ramo = p.id_ramo
                JOIN academia.ramo_malla req
                    ON req.id_ramo = p.id_ramo_requerido
                WHERE rm.id_malla = $1::integer
                  AND req.id_malla = $1::integer
            )SQL",
            pqxx::params{*ctx.idMalla}
        );

        for (const auto& fila : filasPre) {
            ctx.prerrequisitos.emplace_back(
                fila["id_ramo"].as<int>(),
                fila["id_ramo_requerido"].as<int>()
            );
        }
    }

    const auto filasInsc = tx.exec(
        R"SQL(
            WITH notas AS (
                SELECT
                    re.id_inscripcion,
                    SUM(re.calificacion * ev.ponderacion) AS suma_ponderada,
                    SUM(ev.ponderacion) AS ponderacion_calificada,
                    COUNT(*) AS evaluaciones_calificadas
                FROM academia.resultado_evaluacion re
                JOIN academia.evaluacion ev
                    ON ev.id_evaluacion = re.id_evaluacion
                WHERE re.calificacion IS NOT NULL
                GROUP BY re.id_inscripcion
            )
            SELECT
                i.id_inscripcion,
                i.id_curso,
                c.paralelo,
                c.estado AS curso_activo,
                c.id_asignatura,
                a.nombre AS nombre_asignatura,
                a.creditos,
                p.id_periodo,
                p.fecha_inicio::text AS fecha_inicio_periodo,
                p.semestre,
                CONCAT_WS(' ', f.nombres, f.apellido_paterno, f.apellido_materno) AS nombre_docente,
                i.intentos_previos,
                i.fecha_inscripcion::text AS fecha_inscripcion,
                i.fecha_retiro::text AS fecha_retiro,
                CASE
                    WHEN i.resultado_academico = 'Aprobado' THEN 'Aprobado'
                    WHEN i.resultado_academico = 'Reprobado' THEN 'Reprobado'
                    WHEN i.resultado_academico = 'Retirado' OR i.fecha_retiro IS NOT NULL THEN 'Retirado'
                    ELSE 'En curso'
                END AS estado_inscripcion,
                ROUND(n.suma_ponderada / NULLIF(n.ponderacion_calificada, 0), 2)::double precision AS promedio,
                COALESCE(n.ponderacion_calificada, 0)::double precision AS ponderacion_evaluada,
                COALESCE(n.evaluaciones_calificadas, 0)::integer AS evaluaciones_calificadas
            FROM academia.inscripcion_academica i
            JOIN academia.curso c
                ON c.id_curso = i.id_curso
            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura
            JOIN academia.periodo_academico p
                ON p.id_periodo = c.id_periodo
            LEFT JOIN academia.funcionario f
                ON f.rut = c.rut_funcionario
            LEFT JOIN notas n
                ON n.id_inscripcion = i.id_inscripcion
            WHERE i.rut_estudiante = $1
            ORDER BY p.fecha_inicio DESC, p.semestre DESC, a.nombre
        )SQL",
        pqxx::params{rut}
    );

    for (const auto& fila : filasInsc) {
        InscripcionInfo ins;
        ins.idInscripcion = fila["id_inscripcion"].as<int>();
        ins.idCurso = fila["id_curso"].as<int>();
        ins.paralelo = fila["paralelo"].as<int>();
        ins.cursoActivo = !fila["curso_activo"].is_null() && fila["curso_activo"].as<bool>();
        ins.idAsignatura = BaseDatos::texto(fila["id_asignatura"]);
        ins.nombreAsignatura = BaseDatos::texto(fila["nombre_asignatura"]);
        ins.creditos = fila["creditos"].as<int>();
        ins.idPeriodo = fila["id_periodo"].as<int>();
        ins.fechaInicioPeriodo = BaseDatos::texto(fila["fecha_inicio_periodo"]);
        ins.semestrePeriodo = fila["semestre"].as<int>();
        ins.nombreDocente = BaseDatos::texto(fila["nombre_docente"]);
        ins.intentosPrevios = fila["intentos_previos"].as<int>();
        ins.fechaInscripcion = BaseDatos::texto(fila["fecha_inscripcion"]);
        ins.fechaRetiro = BaseDatos::textoOpcional(fila["fecha_retiro"]);
        ins.estadoInscripcion = BaseDatos::texto(fila["estado_inscripcion"]);
        if (!fila["promedio"].is_null()) {
            ins.promedio = fila["promedio"].as<double>();
        }
        ins.ponderacionEvaluada = fila["ponderacion_evaluada"].as<double>();
        ins.evaluacionesCalificadas = fila["evaluaciones_calificadas"].as<int>();
        ctx.inscripciones.push_back(std::move(ins));
    }

    tx.commit();
    return ctx;
}

// ==================================================
// GRAFO DE PRERREQUISITOS Y PROFUNDIDAD CRITICA
// ==================================================

struct GrafoCurricular {
    std::map<int, RamoInfo> porIdRamo;
    std::map<std::string, int> idRamoPorAsignatura;
    std::map<int, std::set<int>> requisitos;  // id_ramo -> {id_ramo_requerido}
    std::map<int, std::set<int>> sucesores;   // id_ramo -> {ramos que dependen de el}
    std::map<int, int> profundidadCritica;    // longitud de cadena hacia adelante
    std::map<int, int> totalDependientes;     // cantidad total de ramos descendientes
};

int calcularProfundidad(
    int idRamo,
    const std::map<int, std::set<int>>& sucesores,
    std::map<int, int>& memo,
    std::set<int>& visitando
) {
    if (auto it = memo.find(idRamo); it != memo.end()) {
        return it->second;
    }
    if (visitando.count(idRamo)) {
        return 0;
    }
    visitando.insert(idRamo);
    int mejor = 0;
    if (auto it = sucesores.find(idRamo); it != sucesores.end()) {
        for (int hijo : it->second) {
            mejor = std::max(mejor, 1 + calcularProfundidad(hijo, sucesores, memo, visitando));
        }
    }
    visitando.erase(idRamo);
    memo[idRamo] = mejor;
    return mejor;
}

std::set<int> obtenerDescendientes(
    int idRamo,
    const std::map<int, std::set<int>>& sucesores
) {
    std::set<int> visitados;
    std::queue<int> cola;
    cola.push(idRamo);
    while (!cola.empty()) {
        const int actual = cola.front();
        cola.pop();
        if (auto it = sucesores.find(actual); it != sucesores.end()) {
            for (int hijo : it->second) {
                if (visitados.insert(hijo).second) {
                    cola.push(hijo);
                }
            }
        }
    }
    return visitados;
}

GrafoCurricular construirGrafo(const ContextoCurricular& ctx) {
    GrafoCurricular g;
    for (const auto& r : ctx.ramosMalla) {
        g.porIdRamo[r.idRamo] = r;
        g.idRamoPorAsignatura[mayusculasAscii(r.idAsignatura)] = r.idRamo;
        g.requisitos[r.idRamo] = {};
        g.sucesores[r.idRamo] = {};
    }
    for (const auto& [dest, req] : ctx.prerrequisitos) {
        if (g.porIdRamo.count(dest) && g.porIdRamo.count(req) && dest != req) {
            g.requisitos[dest].insert(req);
            g.sucesores[req].insert(dest);
        }
    }
    std::set<int> visitando;
    for (const auto& par : g.porIdRamo) {
        const int idRamo = par.first;
        calcularProfundidad(idRamo, g.sucesores, g.profundidadCritica, visitando);
        g.totalDependientes[idRamo] = static_cast<int>(obtenerDescendientes(idRamo, g.sucesores).size());
    }
    return g;
}

// ==================================================
// MOTOR DE SIMULACION SEMESTRE A SEMESTRE
// ==================================================

struct ResultadoEscenario {
    int semestresRestantes = 0;
    int duracionTotalEstimadaSemestres = 0;
    int semestresAtrasoVsNominal = 0;
    int semestresExtraVsMejor = 0;
    int duracionProyectadaSobreNominal = 0;
    std::string egresoEstimado;
    Json planSemestral = Json::array();
};

ResultadoEscenario ejecutarSimulacionEscenario(
    const GrafoCurricular& grafo,
    const std::vector<RamoInfo>& ramosMalla,
    const std::set<std::string>& aprobadosAsig,
    const std::set<std::string>& enCursoAsig,
    const std::set<std::string>& reprobadosEnCurso,
    const std::set<std::string>& reprobadosFuturosEspecificos,
    int maxCreditosSemestre,
    int maxRamosSemestre,
    int reprobacionesAutomaticasPorSemestre,
    int semestresPrevios,
    int duracionNominal
) {
    // Estado al concluir el semestre actualmente en curso
    std::set<std::string> completados = aprobadosAsig;
    for (const auto& cod : enCursoAsig) {
        if (!reprobadosEnCurso.count(cod)) {
            completados.insert(cod);
        }
    }

    std::set<int> pendientes;
    for (const auto& r : ramosMalla) {
        if (!completados.count(mayusculasAscii(r.idAsignatura))) {
            pendientes.insert(r.idRamo);
        }
    }

    Json plan = Json::array();

    // Primer bloque: semestre actualmente en curso (si tiene inscripciones activas en la malla)
    std::vector<RamoInfo> ramosActuales;
    for (const auto& r : ramosMalla) {
        if (enCursoAsig.count(mayusculasAscii(r.idAsignatura))) {
            ramosActuales.push_back(r);
        }
    }
    if (!ramosActuales.empty()) {
        int credActual = 0;
        Json listaActual = Json::array();
        for (const auto& r : ramosActuales) {
            credActual += r.creditos;
            const bool reprueba = reprobadosEnCurso.count(mayusculasAscii(r.idAsignatura)) > 0;
            listaActual.push_back({
                {"id_asignatura", r.idAsignatura},
                {"nombre", r.nombre},
                {"creditos", r.creditos},
                {"numero_semestre_malla", r.numeroSemestre},
                {"estado_simulado", reprueba ? "Reprobado (se repite)" : "Aprobado"}
            });
        }
        plan.push_back({
            {"etiqueta", "Semestre actual (en curso)"},
            {"numero_paso", 0},
            {"creditos", credActual},
            {"ramos", listaActual}
        });
    }

    // Semestres proyectados respetando grafo de prerrequisitos
    std::map<int, int> repeticionesAplicadas;
    constexpr int MAX_SEMESTRES_PROYECTADOS = 24;
    int paso = 0;

    while (!pendientes.empty() && paso < MAX_SEMESTRES_PROYECTADOS) {
        ++paso;

        std::vector<RamoInfo> elegibles;
        for (int idRamo : pendientes) {
            bool listo = true;
            if (auto it = grafo.requisitos.find(idRamo); it != grafo.requisitos.end()) {
                for (int req : it->second) {
                    if (pendientes.count(req)) {
                        listo = false;
                        break;
                    }
                }
            }
            if (listo) {
                elegibles.push_back(grafo.porIdRamo.at(idRamo));
            }
        }

        if (elegibles.empty()) {
            // Resguardo ante ciclos inesperados en datos: liberar el de menor semestre
            int mejorId = *pendientes.begin();
            for (int idRamo : pendientes) {
                if (grafo.porIdRamo.at(idRamo).numeroSemestre <
                    grafo.porIdRamo.at(mejorId).numeroSemestre) {
                    mejorId = idRamo;
                }
            }
            elegibles.push_back(grafo.porIdRamo.at(mejorId));
        }

        // Priorizar siempre ramos de mayor profundidad en ruta critica y luego menor semestre
        std::sort(
            elegibles.begin(),
            elegibles.end(),
            [&](const RamoInfo& a, const RamoInfo& b) {
                const int pa = grafo.profundidadCritica.at(a.idRamo);
                const int pb = grafo.profundidadCritica.at(b.idRamo);
                if (pa != pb) return pa > pb;
                const int da = grafo.totalDependientes.at(a.idRamo);
                const int db = grafo.totalDependientes.at(b.idRamo);
                if (da != db) return da > db;
                if (a.numeroSemestre != b.numeroSemestre) return a.numeroSemestre < b.numeroSemestre;
                return a.nombre < b.nombre;
            }
        );

        std::vector<RamoInfo> tomados;
        int creditosSem = 0;
        for (const auto& r : elegibles) {
            if (static_cast<int>(tomados.size()) >= maxRamosSemestre) {
                break;
            }
            if (!tomados.empty() && creditosSem + r.creditos > maxCreditosSemestre) {
                continue;
            }
            tomados.push_back(r);
            creditosSem += r.creditos;
        }

        std::set<int> reprobadosEsteSem;

        // 1) Reprobaciones especificas elegidas por el usuario para ramos futuros (una sola vez cada una)
        for (const auto& r : tomados) {
            const std::string cod = mayusculasAscii(r.idAsignatura);
            if (reprobadosFuturosEspecificos.count(cod) && repeticionesAplicadas[r.idRamo] < 1) {
                reprobadosEsteSem.insert(r.idRamo);
                repeticionesAplicadas[r.idRamo] += 1;
            }
        }

        // 2) Reprobaciones automaticas en ruta critica (escenario peor caso)
        if (reprobacionesAutomaticasPorSemestre > 0 && pendientes.size() > 1) {
            int asignadas = static_cast<int>(reprobadosEsteSem.size());
            for (const auto& r : tomados) {
                if (asignadas >= reprobacionesAutomaticasPorSemestre) {
                    break;
                }
                if (!reprobadosEsteSem.count(r.idRamo) && repeticionesAplicadas[r.idRamo] < 1) {
                    reprobadosEsteSem.insert(r.idRamo);
                    repeticionesAplicadas[r.idRamo] += 1;
                    ++asignadas;
                }
            }
        }

        Json ramosJson = Json::array();
        for (const auto& r : tomados) {
            const bool reprueba = reprobadosEsteSem.count(r.idRamo) > 0;
            if (!reprueba) {
                pendientes.erase(r.idRamo);
            }
            ramosJson.push_back({
                {"id_asignatura", r.idAsignatura},
                {"nombre", r.nombre},
                {"creditos", r.creditos},
                {"numero_semestre_malla", r.numeroSemestre},
                {"estado_simulado", reprueba ? "Reprobado (se repite)" : "Aprobado"}
            });
        }

        plan.push_back({
            {"etiqueta", "Semestre proyectado +" + std::to_string(paso)},
            {"numero_paso", paso},
            {"creditos", creditosSem},
            {"ramos", ramosJson}
        });
    }

    ResultadoEscenario res;
    res.semestresRestantes = static_cast<int>(plan.size());
    res.duracionTotalEstimadaSemestres = semestresPrevios + res.semestresRestantes;
    res.semestresAtrasoVsNominal = duracionNominal > 0
        ? std::max(0, res.duracionTotalEstimadaSemestres - duracionNominal)
        : 0;
    res.egresoEstimado = calcularEgresoEstimado(res.semestresRestantes);
    res.planSemestral = std::move(plan);
    return res;
}

Json serializarEscenario(const ResultadoEscenario& r) {
    return {
        {"semestres_restantes", r.semestresRestantes},
        {"anios_restantes", redondear1(static_cast<double>(r.semestresRestantes) / 2.0)},
        {"duracion_total_semestres", r.duracionTotalEstimadaSemestres},
        {"duracion_total_anios", redondear1(static_cast<double>(r.duracionTotalEstimadaSemestres) / 2.0)},
        {"duracion_proyectada_sobre_nominal", r.duracionProyectadaSobreNominal},
        {"anios_proyectados_sobre_nominal", redondear1(static_cast<double>(r.duracionProyectadaSobreNominal) / 2.0)},
        {"semestres_atraso_vs_nominal", r.semestresAtrasoVsNominal},
        {"semestres_extra_vs_mejor", r.semestresExtraVsMejor},
        {"egreso_estimado", r.egresoEstimado},
        {"plan_semestral", r.planSemestral}
    };
}

} // namespace

// ==================================================
// SIMULACION COMPLETA DE DURACION ACADEMICA
// ==================================================

Json SimuladorDuracion::simularDuracion(
    const std::string& rutEstudiante,
    const ParametrosSimulacionDuracion& parametros
) const {
    const ContextoCurricular ctx = cargarContexto(rutEstudiante);

    if (!ctx.idMalla.has_value() || ctx.ramosMalla.empty()) {
        throw OperacionNoPermitida(
            "El estudiante no posee una malla curricular activa con asignaturas asociadas para simular."
        );
    }

    const int maxCred = std::clamp(parametros.maxCreditosSemestre, 10, 60);
    const int maxRamos = std::clamp(parametros.maxRamosSemestre, 1, 12);
    const int reprobPeor = std::clamp(parametros.reprobacionesPeorCaso, 1, 3);
    const std::string modoPeor =
        (parametros.modoEnCursoPeor == "todos" || parametros.modoEnCursoPeor == "uno")
            ? parametros.modoEnCursoPeor
            : "riesgo";

    const GrafoCurricular grafo = construirGrafo(ctx);

    std::set<std::string> aprobadosAsig;
    std::set<std::string> enCursoAsig;
    std::set<std::string> enRiesgoAsig;
    std::set<int> periodosActivos;
    std::set<int> periodosHistoricos;
    std::map<std::string, const InscripcionInfo*> inscEnCursoPorCod;

    for (const auto& ins : ctx.inscripciones) {
        const std::string cod = mayusculasAscii(ins.idAsignatura);
        if (ins.estadoInscripcion == "Aprobado") {
            aprobadosAsig.insert(cod);
            periodosHistoricos.insert(ins.idPeriodo);
        } else if (ins.estadoInscripcion == "Reprobado") {
            periodosHistoricos.insert(ins.idPeriodo);
        } else if (ins.estadoInscripcion == "En curso") {
            enCursoAsig.insert(cod);
            periodosActivos.insert(ins.idPeriodo);
            inscEnCursoPorCod[cod] = &ins;
            if ((ins.promedio.has_value() && *ins.promedio < 4.0) || ins.intentosPrevios >= 1) {
                enRiesgoAsig.insert(cod);
            }
        }
    }

    int semestresPrevios = 0;
    for (int idPer : periodosHistoricos) {
        if (!periodosActivos.count(idPer)) {
            ++semestresPrevios;
        }
    }

    int totalCreditosMalla = 0;
    int creditosAprobadosMalla = 0;
    int ramosAprobadosMalla = 0;
    int ramosEnCursoMalla = 0;
    Json detalleEnCurso = Json::array();

    for (const auto& r : ctx.ramosMalla) {
        const std::string cod = mayusculasAscii(r.idAsignatura);
        totalCreditosMalla += r.creditos;
        if (aprobadosAsig.count(cod)) {
            ++ramosAprobadosMalla;
            creditosAprobadosMalla += r.creditos;
        } else if (enCursoAsig.count(cod)) {
            ++ramosEnCursoMalla;
            const auto* ins = inscEnCursoPorCod.count(cod) ? inscEnCursoPorCod.at(cod) : nullptr;
            detalleEnCurso.push_back({
                {"id_asignatura", r.idAsignatura},
                {"nombre", r.nombre},
                {"creditos", r.creditos},
                {"numero_semestre", r.numeroSemestre},
                {"promedio", (ins && ins->promedio.has_value()) ? Json(*ins->promedio) : Json(nullptr)},
                {"intentos_previos", ins ? ins->intentosPrevios : 0},
                {"en_riesgo", enRiesgoAsig.count(cod) > 0},
                {"ramos_dependientes", grafo.totalDependientes.at(r.idRamo)},
                {"profundidad_critica", grafo.profundidadCritica.at(r.idRamo)}
            });
        }
    }

    const int totalRamosMalla = static_cast<int>(ctx.ramosMalla.size());
    const int ramosPendientesMalla = std::max(0, totalRamosMalla - ramosAprobadosMalla - ramosEnCursoMalla);
    const int duracionNominal = ctx.cantidadSemestres > 0 ? ctx.cantidadSemestres : 10;

    // --------------------------------------------------
    // 1) MEJOR CASO (0 reprobaciones)
    // --------------------------------------------------
    ResultadoEscenario mejor = ejecutarSimulacionEscenario(
        grafo,
        ctx.ramosMalla,
        aprobadosAsig,
        enCursoAsig,
        {},
        {},
        maxCred,
        maxRamos,
        0,
        semestresPrevios,
        duracionNominal
    );
    mejor.semestresExtraVsMejor = 0;
    mejor.duracionProyectadaSobreNominal = std::max(duracionNominal, mejor.duracionTotalEstimadaSemestres);

    // --------------------------------------------------
    // 2) ESCENARIO SIMULADO (reprobando ramos especificos o los en riesgo)
    // --------------------------------------------------
    std::set<std::string> reprobEnCursoSim;
    std::set<std::string> reprobFuturosSim;
    std::vector<std::string> ramosAplicadosSim;

    if (!parametros.ramosReprobadosSimulados.empty()) {
        for (const auto& crudo : parametros.ramosReprobadosSimulados) {
            const std::string cod = mayusculasAscii(recortar(crudo));
            if (cod.empty() || !grafo.idRamoPorAsignatura.count(cod) || aprobadosAsig.count(cod)) {
                continue;
            }
            if (enCursoAsig.count(cod)) {
                if (reprobEnCursoSim.insert(cod).second) {
                    ramosAplicadosSim.push_back(cod);
                }
            } else {
                if (reprobFuturosSim.insert(cod).second) {
                    ramosAplicadosSim.push_back(cod);
                }
            }
        }
    } else {
        // Por defecto: simular reprobando los ramos actuales en riesgo (o el mas critico en curso)
        if (!enRiesgoAsig.empty()) {
            for (const auto& cod : enRiesgoAsig) {
                reprobEnCursoSim.insert(cod);
                ramosAplicadosSim.push_back(cod);
            }
        } else if (!enCursoAsig.empty()) {
            std::string masCritico = *enCursoAsig.begin();
            int mejorProf = -1;
            for (const auto& cod : enCursoAsig) {
                if (auto it = grafo.idRamoPorAsignatura.find(cod); it != grafo.idRamoPorAsignatura.end()) {
                    const int p = grafo.profundidadCritica.at(it->second);
                    if (p > mejorProf) {
                        mejorProf = p;
                        masCritico = cod;
                    }
                }
            }
            reprobEnCursoSim.insert(masCritico);
            ramosAplicadosSim.push_back(masCritico);
        }
    }

    ResultadoEscenario simulado = ejecutarSimulacionEscenario(
        grafo,
        ctx.ramosMalla,
        aprobadosAsig,
        enCursoAsig,
        reprobEnCursoSim,
        reprobFuturosSim,
        maxCred,
        maxRamos,
        0,
        semestresPrevios,
        duracionNominal
    );
    simulado.semestresExtraVsMejor = std::max(0, simulado.semestresRestantes - mejor.semestresRestantes);
    simulado.duracionProyectadaSobreNominal =
        std::max(duracionNominal + simulado.semestresExtraVsMejor, simulado.duracionTotalEstimadaSemestres);

    // Ramos impactados directamente por los ramos marcados como reprobados
    std::set<int> idsImpactados;
    for (const auto& cod : ramosAplicadosSim) {
        if (auto it = grafo.idRamoPorAsignatura.find(cod); it != grafo.idRamoPorAsignatura.end()) {
            auto desc = obtenerDescendientes(it->second, grafo.sucesores);
            idsImpactados.insert(desc.begin(), desc.end());
        }
    }
    Json ramosImpactadosJson = Json::array();
    for (int idR : idsImpactados) {
        const auto& r = grafo.porIdRamo.at(idR);
        if (!aprobadosAsig.count(mayusculasAscii(r.idAsignatura))) {
            ramosImpactadosJson.push_back({
                {"id_asignatura", r.idAsignatura},
                {"nombre", r.nombre},
                {"numero_semestre", r.numeroSemestre}
            });
        }
    }

    // --------------------------------------------------
    // 3) PEOR CASO (atraso sistematico en ruta critica)
    // --------------------------------------------------
    std::set<std::string> reprobEnCursoPeor;
    if (modoPeor == "todos") {
        reprobEnCursoPeor = enCursoAsig;
    } else if (modoPeor == "uno" && !enCursoAsig.empty()) {
        std::string masCritico = *enCursoAsig.begin();
        int mejorProf = -1;
        for (const auto& cod : enCursoAsig) {
            if (auto it = grafo.idRamoPorAsignatura.find(cod); it != grafo.idRamoPorAsignatura.end()) {
                const int p = grafo.profundidadCritica.at(it->second);
                if (p > mejorProf) {
                    mejorProf = p;
                    masCritico = cod;
                }
            }
        }
        reprobEnCursoPeor.insert(masCritico);
    } else {
        if (!enRiesgoAsig.empty()) {
            reprobEnCursoPeor = enRiesgoAsig;
        } else if (!enCursoAsig.empty()) {
            std::string masCritico = *enCursoAsig.begin();
            int mejorProf = -1;
            for (const auto& cod : enCursoAsig) {
                if (auto it = grafo.idRamoPorAsignatura.find(cod); it != grafo.idRamoPorAsignatura.end()) {
                    const int p = grafo.profundidadCritica.at(it->second);
                    if (p > mejorProf) {
                        mejorProf = p;
                        masCritico = cod;
                    }
                }
            }
            reprobEnCursoPeor.insert(masCritico);
        }
    }

    ResultadoEscenario peor = ejecutarSimulacionEscenario(
        grafo,
        ctx.ramosMalla,
        aprobadosAsig,
        enCursoAsig,
        reprobEnCursoPeor,
        {},
        maxCred,
        maxRamos,
        reprobPeor,
        semestresPrevios,
        duracionNominal
    );
    peor.semestresExtraVsMejor = std::max(0, peor.semestresRestantes - mejor.semestresRestantes);
    peor.duracionProyectadaSobreNominal =
        std::max(duracionNominal + peor.semestresExtraVsMejor, peor.duracionTotalEstimadaSemestres);

    const double avancePct = totalRamosMalla > 0
        ? redondear1(100.0 * static_cast<double>(ramosAprobadosMalla) / static_cast<double>(totalRamosMalla))
        : 0.0;

    Json escenarioSimJson = serializarEscenario(simulado);
    escenarioSimJson["ramos_reprobados_aplicados"] = ramosAplicadosSim;
    escenarioSimJson["ramos_impactados"] = ramosImpactadosJson;
    escenarioSimJson["total_ramos_impactados"] = ramosImpactadosJson.size();

    return {
        {"estudiante", {
            {"rut", ctx.rut},
            {"nombre_completo", ctx.nombreCompleto},
            {"correo_institucional", ctx.correoInstitucional}
        }},
        {"carrera", {
            {"nombre_carrera", ctx.nombreCarrera},
            {"nombre_facultad", ctx.nombreFacultad},
            {"id_malla", *ctx.idMalla},
            {"nombre_malla", ctx.nombreMalla},
            {"anio_vigencia", ctx.anioVigencia},
            {"duracion_nominal_semestres", duracionNominal},
            {"duracion_nominal_anios", redondear1(static_cast<double>(duracionNominal) / 2.0)},
            {"total_ramos_malla", totalRamosMalla},
            {"total_creditos_malla", totalCreditosMalla},
            {"total_prerrequisitos", ctx.prerrequisitos.size()}
        }},
        {"situacion_actual", {
            {"estado_trayectoria", ctx.estadoTrayectoria},
            {"fecha_ingreso", ctx.fechaIngreso},
            {"semestres_cursados_previos", semestresPrevios},
            {"ramos_aprobados", ramosAprobadosMalla},
            {"creditos_aprobados", creditosAprobadosMalla},
            {"ramos_en_curso", ramosEnCursoMalla},
            {"ramos_pendientes", ramosPendientesMalla},
            {"avance_porcentaje", avancePct},
            {"ramos_en_curso_detalle", detalleEnCurso}
        }},
        {"parametros_aplicados", {
            {"max_creditos_semestre", maxCred},
            {"max_ramos_semestre", maxRamos},
            {"reprobaciones_peor_caso", reprobPeor},
            {"modo_en_curso_peor", modoPeor},
            {"ramos_reprobados_simulados", ramosAplicadosSim}
        }},
        {"rango_estimado", {
            {"minimo_semestres", mejor.duracionProyectadaSobreNominal},
            {"minimo_anios", redondear1(static_cast<double>(mejor.duracionProyectadaSobreNominal) / 2.0)},
            {"maximo_semestres", peor.duracionProyectadaSobreNominal},
            {"maximo_anios", redondear1(static_cast<double>(peor.duracionProyectadaSobreNominal) / 2.0)},
            {"brecha_semestres", peor.semestresExtraVsMejor}
        }},
        {"escenarios", {
            {"mejor_caso", serializarEscenario(mejor)},
            {"escenario_simulado", escenarioSimJson},
            {"peor_caso", serializarEscenario(peor)}
        }}
    };
}

// ==================================================
// DASHBOARD PERSONAL Y ALERTAS CONSOLIDADAS (ESTUDIANTE)
// ==================================================

Json SimuladorDuracion::dashboardYAlertas(
    const std::string& rutEstudiante
) const {
    const ContextoCurricular ctx = cargarContexto(rutEstudiante);
    const GrafoCurricular grafo = construirGrafo(ctx);

    std::set<std::string> aprobadosAsig;
    std::set<std::string> enCursoAsig;
    std::set<int> periodosActivos;
    std::set<int> periodosHistoricos;

    int aprobadasTotal = 0;
    int reprobadasTotal = 0;
    int retiradasTotal = 0;
    int enCursoTotal = 0;
    int creditosAprobadosTotal = 0;
    double sumaPromedios = 0.0;
    int conPromedio = 0;

    Json cursosEnCursoJson = Json::array();
    Json alertasJson = Json::array();
    int alertasAltas = 0;

    for (const auto& ins : ctx.inscripciones) {
        const std::string cod = mayusculasAscii(ins.idAsignatura);

        if (ins.estadoInscripcion == "Aprobado") {
            ++aprobadasTotal;
            aprobadosAsig.insert(cod);
            creditosAprobadosTotal += ins.creditos;
            periodosHistoricos.insert(ins.idPeriodo);
        } else if (ins.estadoInscripcion == "Reprobado") {
            ++reprobadasTotal;
            periodosHistoricos.insert(ins.idPeriodo);
        } else if (ins.estadoInscripcion == "Retirado") {
            ++retiradasTotal;
        } else {
            ++enCursoTotal;
            enCursoAsig.insert(cod);
            periodosActivos.insert(ins.idPeriodo);
        }

        if (ins.estadoInscripcion != "Retirado" && ins.promedio.has_value()) {
            sumaPromedios += *ins.promedio;
            ++conPromedio;
        }
    }

    // Construir alertas preventivas consolidadas (solo resultados/alertas, sin IA)
    for (const auto& ins : ctx.inscripciones) {
        if (ins.estadoInscripcion != "En curso") {
            continue;
        }
        const std::string cod = mayusculasAscii(ins.idAsignatura);
        int ramosDependientes = 0;
        if (auto it = grafo.idRamoPorAsignatura.find(cod); it != grafo.idRamoPorAsignatura.end()) {
            ramosDependientes = grafo.totalDependientes.at(it->second);
        }

        std::vector<std::string> motivos;
        std::string severidad = "ninguna";
        std::string accionSugerida = "Mantener ritmo de estudio y revisar calendario de evaluaciones.";

        if (ins.promedio.has_value() && *ins.promedio < 4.0) {
            motivos.push_back(
                "Promedio parcial bajo nota de aprobacion (" +
                std::to_string(redondear2(*ins.promedio)).substr(0, 4) + ")"
            );
            severidad = "alta";
            accionSugerida = "Priorizar proximas evaluaciones y revisar recomendaciones academicas.";
        } else if (ins.promedio.has_value() && *ins.promedio < 4.5) {
            motivos.push_back("Promedio parcial cercano al limite de aprobacion (< 4,50)");
            severidad = "media";
            accionSugerida = "Reforzar contenidos antes de las evaluaciones de mayor ponderacion.";
        }

        if (ins.intentosPrevios >= 1) {
            motivos.push_back(
                "Asignatura cursada anteriormente (" +
                std::to_string(ins.intentosPrevios) + " intento(s) previo(s))"
            );
            if (ins.intentosPrevios >= 2 || (ins.promedio.has_value() && *ins.promedio < 4.5)) {
                severidad = "alta";
            } else if (severidad == "ninguna") {
                severidad = "media";
            }
        }

        if (!ins.promedio.has_value() && ins.evaluacionesCalificadas == 0) {
            motivos.push_back("Sin evaluaciones calificadas registradas todavia");
            if (severidad == "ninguna") {
                severidad = "media";
            }
        }

        if (ramosDependientes > 0 && severidad != "ninguna") {
            motivos.push_back(
                "Es prerrequisito de " + std::to_string(ramosDependientes) +
                " asignatura(s) futura(s): reprobarla puede atrasar tu egreso"
            );
        }

        if (!motivos.empty()) {
            if (severidad == "alta") {
                ++alertasAltas;
            }
            alertasJson.push_back({
                {"id_inscripcion", ins.idInscripcion},
                {"id_curso", ins.idCurso},
                {"id_asignatura", ins.idAsignatura},
                {"nombre_asignatura", ins.nombreAsignatura},
                {"severidad", severidad},
                {"promedio", ins.promedio.has_value() ? Json(*ins.promedio) : Json(nullptr)},
                {"ponderacion_evaluada", ins.ponderacionEvaluada},
                {"intentos_previos", ins.intentosPrevios},
                {"ramos_dependientes", ramosDependientes},
                {"motivos", motivos},
                {"accion_sugerida", accionSugerida}
            });
        }

        cursosEnCursoJson.push_back({
            {"id_inscripcion", ins.idInscripcion},
            {"id_curso", ins.idCurso},
            {"id_asignatura", ins.idAsignatura},
            {"nombre_asignatura", ins.nombreAsignatura},
            {"paralelo", ins.paralelo},
            {"periodo", textoPeriodo(ins.fechaInicioPeriodo, ins.semestrePeriodo)},
            {"nombre_docente", ins.nombreDocente},
            {"promedio", ins.promedio.has_value() ? Json(*ins.promedio) : Json(nullptr)},
            {"ponderacion_evaluada", ins.ponderacionEvaluada},
            {"evaluaciones_calificadas", ins.evaluacionesCalificadas},
            {"intentos_previos", ins.intentosPrevios},
            {"ramos_dependientes", ramosDependientes},
            {"severidad_alerta", severidad}
        });
    }

    // Ordenar alertas: severidad alta primero
    std::sort(
        alertasJson.begin(),
        alertasJson.end(),
        [](const Json& a, const Json& b) {
            const int sa = a.value("severidad", "") == "alta" ? 0 : 1;
            const int sb = b.value("severidad", "") == "alta" ? 0 : 1;
            if (sa != sb) return sa < sb;
            return a.value("ramos_dependientes", 0) > b.value("ramos_dependientes", 0);
        }
    );

    int totalCreditosMalla = 0;
    int creditosAprobadosMalla = 0;
    int ramosAprobadosMalla = 0;
    for (const auto& r : ctx.ramosMalla) {
        totalCreditosMalla += r.creditos;
        if (aprobadosAsig.count(mayusculasAscii(r.idAsignatura))) {
            ++ramosAprobadosMalla;
            creditosAprobadosMalla += r.creditos;
        }
    }

    const int totalRamosMalla = static_cast<int>(ctx.ramosMalla.size());
    const double avanceRamosPct = totalRamosMalla > 0
        ? redondear1(100.0 * static_cast<double>(ramosAprobadosMalla) / static_cast<double>(totalRamosMalla))
        : 0.0;
    const double avanceCreditosPct = totalCreditosMalla > 0
        ? redondear1(100.0 * static_cast<double>(creditosAprobadosMalla) / static_cast<double>(totalCreditosMalla))
        : 0.0;

    // Vista previa rapida de duracion estimada (nominal vs mejor vs peor caso)
    Json resumenDuracion = nullptr;
    if (ctx.idMalla.has_value() && !ctx.ramosMalla.empty()) {
        int semestresPrevios = 0;
        for (int idPer : periodosHistoricos) {
            if (!periodosActivos.count(idPer)) {
                ++semestresPrevios;
            }
        }
        const int durNominal = ctx.cantidadSemestres > 0 ? ctx.cantidadSemestres : 10;

        std::set<std::string> riesgoActual;
        for (const auto& ins : ctx.inscripciones) {
            if (ins.estadoInscripcion == "En curso" &&
                ((ins.promedio.has_value() && *ins.promedio < 4.0) || ins.intentosPrevios >= 1)) {
                riesgoActual.insert(mayusculasAscii(ins.idAsignatura));
            }
        }
        if (riesgoActual.empty() && !enCursoAsig.empty()) {
            riesgoActual.insert(*enCursoAsig.begin());
        }

        const auto mejor = ejecutarSimulacionEscenario(
            grafo, ctx.ramosMalla, aprobadosAsig, enCursoAsig, {}, {}, 30, 6, 0, semestresPrevios, durNominal
        );
        const auto peor = ejecutarSimulacionEscenario(
            grafo, ctx.ramosMalla, aprobadosAsig, enCursoAsig, riesgoActual, {}, 30, 6, 1, semestresPrevios, durNominal
        );
        const int extraPeor = std::max(0, peor.semestresRestantes - mejor.semestresRestantes);

        resumenDuracion = {
            {"duracion_nominal_semestres", durNominal},
            {"duracion_nominal_anios", redondear1(static_cast<double>(durNominal) / 2.0)},
            {"semestres_restantes_mejor", mejor.semestresRestantes},
            {"semestres_restantes_peor", peor.semestresRestantes},
            {"duracion_estimada_min_semestres", std::max(durNominal, mejor.duracionTotalEstimadaSemestres)},
            {"duracion_estimada_max_semestres", std::max(durNominal + extraPeor, peor.duracionTotalEstimadaSemestres)},
            {"egreso_mejor", mejor.egresoEstimado},
            {"egreso_peor", peor.egresoEstimado}
        };
    }

    const Json promedioGeneral = conPromedio > 0
        ? Json(redondear2(sumaPromedios / static_cast<double>(conPromedio)))
        : Json(nullptr);

    return {
        {"estudiante", {
            {"rut", ctx.rut},
            {"nombre_completo", ctx.nombreCompleto},
            {"correo_institucional", ctx.correoInstitucional},
            {"nombre_carrera", ctx.nombreCarrera},
            {"nombre_facultad", ctx.nombreFacultad},
            {"nombre_malla", ctx.nombreMalla},
            {"estado_trayectoria", ctx.estadoTrayectoria},
            {"fecha_ingreso", ctx.fechaIngreso},
            {"duracion_nominal_semestres", ctx.cantidadSemestres}
        }},
        {"kpis", {
            {"promedio_general", promedioGeneral},
            {"avance_ramos_pct", avanceRamosPct},
            {"avance_creditos_pct", avanceCreditosPct},
            {"ramos_aprobados", ramosAprobadosMalla},
            {"total_ramos_malla", totalRamosMalla},
            {"creditos_aprobados", creditosAprobadosMalla > 0 ? creditosAprobadosMalla : creditosAprobadosTotal},
            {"total_creditos_malla", totalCreditosMalla},
            {"cursos_en_curso", enCursoTotal},
            {"aprobadas_total", aprobadasTotal},
            {"reprobadas_total", reprobadasTotal},
            {"retiradas_total", retiradasTotal},
            {"alertas_activas", alertasJson.size()},
            {"alertas_altas", alertasAltas}
        }},
        {"resumen_duracion", resumenDuracion},
        {"alertas", alertasJson},
        {"cursos_en_curso", cursosEnCursoJson}
    };
}
