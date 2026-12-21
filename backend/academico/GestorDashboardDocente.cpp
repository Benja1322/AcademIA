#include "academico/GestorDashboardDocente.hpp"

#include "db/BaseDatos.h"
#include "dominio/Excepciones.h"
#include "util/ValidadorRut.hpp"

#include <pqxx/pqxx>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Json = nlohmann::json;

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

std::string formatearNotaTexto(double nota) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << nota;
    return oss.str();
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

std::string normalizarRutDocente(const std::string& rutCrudo) {
    const std::string rut = ValidadorRut::normalizar(recortar(rutCrudo));
    if (!ValidadorRut::validar(rut)) {
        throw std::invalid_argument("El RUT del docente no es valido.");
    }
    return rut;
}

struct EvaluacionRiesgo {
    std::string severidad = "ninguna"; // "alta", "media", "ninguna"
    std::vector<std::string> motivos;
};

EvaluacionRiesgo evaluarRiesgoEstudiante(
    const std::optional<double>& promedio,
    int intentosPrevios,
    int evaluacionesCalificadas,
    int evaluacionesDefinidasCurso
) {
    EvaluacionRiesgo res;

    if (promedio.has_value() && *promedio < 4.0) {
        res.motivos.push_back(
            "Promedio parcial bajo nota de aprobacion (" +
            formatearNotaTexto(*promedio) + ")"
        );
        res.severidad = "alta";
    } else if (promedio.has_value() && *promedio < 4.5) {
        res.motivos.push_back(
            "Promedio cercano al limite de aprobacion (" +
            formatearNotaTexto(*promedio) + ")"
        );
        res.severidad = "media";
    }

    if (intentosPrevios >= 1) {
        res.motivos.push_back(
            "Estudiante con " + std::to_string(intentosPrevios) +
            " intento(s) previo(s) en la asignatura"
        );
        if (intentosPrevios >= 2 || (promedio.has_value() && *promedio < 4.5)) {
            res.severidad = "alta";
        } else if (res.severidad == "ninguna") {
            res.severidad = "media";
        }
    }

    if (!promedio.has_value() && evaluacionesDefinidasCurso > 0 && evaluacionesCalificadas == 0) {
        res.motivos.push_back("Sin calificaciones registradas en evaluaciones del curso");
        if (res.severidad == "ninguna") {
            res.severidad = "media";
        }
    }

    return res;
}

// CTE comun de situacion de inscripciones (alineada con RepositorioReportes).
const std::string CTE_BASE = R"SQL(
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
    ),
    insc AS (
        SELECT
            i.id_inscripcion,
            i.id_curso,
            i.rut_estudiante,
            i.intentos_previos,
            CASE
                WHEN i.resultado_academico = 'Aprobado' THEN 'Aprobado'
                WHEN i.resultado_academico = 'Reprobado' THEN 'Reprobado'
                WHEN i.resultado_academico = 'Retirado' OR i.fecha_retiro IS NOT NULL THEN 'Retirado'
                ELSE 'En curso'
            END AS estado_inscripcion,
            ROUND(
                (n.suma_ponderada / NULLIF(n.ponderacion_calificada, 0))::numeric,
                2
            ) AS promedio,
            COALESCE(n.ponderacion_calificada, 0)::numeric AS ponderacion_evaluada,
            COALESCE(n.evaluaciones_calificadas, 0)::integer AS evaluaciones_calificadas
        FROM academia.inscripcion_academica i
        LEFT JOIN notas n
            ON n.id_inscripcion = i.id_inscripcion
    ),
    ev_curso AS (
        SELECT
            ev.id_curso,
            COUNT(*)::integer AS evaluaciones_definidas,
            COALESCE(SUM(ev.ponderacion), 0)::numeric AS ponderacion_definida
        FROM academia.evaluacion ev
        GROUP BY ev.id_curso
    )
)SQL";

} // namespace

// ==================================================
// DASHBOARD CONSOLIDADO DEL DOCENTE
// ==================================================

Json GestorDashboardDocente::dashboardDocente(
    const std::string& rutDocenteCrudo
) const {
    const std::string rutDocente = normalizarRutDocente(rutDocenteCrudo);

    BaseDatos bd;
    auto conexion = bd.conectar();
    pqxx::read_transaction tx(conexion);

    // 1. Datos basicos del docente
    const auto filasDoc = tx.exec(
        R"SQL(
            SELECT
                f.rut,
                CONCAT_WS(' ', f.nombres, f.apellido_paterno, f.apellido_materno) AS nombre_completo,
                f.correo_institucional,
                f.estado
            FROM academia.funcionario f
            WHERE f.rut = $1
            LIMIT 1
        )SQL",
        pqxx::params{rutDocente}
    );

    if (filasDoc.empty()) {
        throw NoEncontrado("No se encontro la ficha del docente autenticado.");
    }

    const Json docenteJson = {
        {"rut", BaseDatos::texto(filasDoc[0]["rut"])},
        {"nombre_completo", BaseDatos::texto(filasDoc[0]["nombre_completo"])},
        {"correo_institucional", BaseDatos::texto(filasDoc[0]["correo_institucional"])},
        {"estado", !filasDoc[0]["estado"].is_null() && filasDoc[0]["estado"].as<bool>()}
    };

    // 2. Cursos del docente (activos e historicos) con metricas agregadas
    const auto filasCursos = tx.exec(
        CTE_BASE + R"SQL(
            SELECT
                c.id_curso,
                c.paralelo,
                c.estado AS curso_activo,
                a.id_asignatura,
                a.nombre AS nombre_asignatura,
                p.id_periodo,
                p.fecha_inicio::text AS fecha_inicio_periodo,
                p.semestre,
                COALESCE(ec.evaluaciones_definidas, 0) AS evaluaciones_definidas,
                COALESCE(ec.ponderacion_definida, 0)::double precision AS ponderacion_definida,
                COUNT(x.id_inscripcion)::integer AS inscritos,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'En curso')::integer AS en_curso,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Aprobado')::integer AS aprobados,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Reprobado')::integer AS reprobados,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Retirado')::integer AS retirados,
                ROUND(
                    100.0 * COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Aprobado')
                    / NULLIF(
                        COUNT(*) FILTER (WHERE x.estado_inscripcion IN ('Aprobado', 'Reprobado')),
                        0
                    ),
                    1
                )::double precision AS tasa_aprobacion,
                ROUND(
                    (AVG(x.promedio) FILTER (WHERE x.estado_inscripcion <> 'Retirado'))::numeric,
                    2
                )::double precision AS promedio,
                COUNT(*) FILTER (
                    WHERE x.estado_inscripcion = 'En curso' AND x.promedio < 4.0
                )::integer AS bajo_cuatro,
                COALESCE(
                    SUM(x.evaluaciones_calificadas) FILTER (WHERE x.estado_inscripcion = 'En curso'),
                    0
                )::integer AS notas_registradas_en_curso
            FROM academia.curso c
            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura
            JOIN academia.periodo_academico p
                ON p.id_periodo = c.id_periodo
            LEFT JOIN insc x
                ON x.id_curso = c.id_curso
            LEFT JOIN ev_curso ec
                ON ec.id_curso = c.id_curso
            WHERE c.rut_funcionario = $1
            GROUP BY
                c.id_curso, a.id_asignatura, p.id_periodo,
                ec.evaluaciones_definidas, ec.ponderacion_definida
            ORDER BY c.estado DESC, p.fecha_inicio DESC, a.nombre, c.paralelo
        )SQL",
        pqxx::params{rutDocente}
    );

    int cursosTotales = 0;
    int cursosActivosCount = 0;
    int estudiantesEnCursoTotal = 0;
    int evaluacionesActivasTotal = 0;
    int notasPendientesTotal = 0;
    int cursosPonderacionIncompleta = 0;
    double sumaPromCursosActivos = 0.0;
    int cursosActivosConProm = 0;

    Json cursosActivosJson = Json::array();
    std::map<int, int> evaluacionesPorCurso;

    for (const auto& f : filasCursos) {
        ++cursosTotales;
        const int idCurso = f["id_curso"].as<int>();
        const bool activo = !f["curso_activo"].is_null() && f["curso_activo"].as<bool>();
        const int enCurso = f["en_curso"].as<int>();
        const int evDef = f["evaluaciones_definidas"].as<int>();
        const double pondDef = f["ponderacion_definida"].as<double>();
        const int notasReg = f["notas_registradas_en_curso"].as<int>();
        const int notasEsp = enCurso * evDef;
        const int notasPend = std::max(0, notasEsp - notasReg);

        evaluacionesPorCurso[idCurso] = evDef;

        if (!activo) {
            continue;
        }

        ++cursosActivosCount;
        estudiantesEnCursoTotal += enCurso;
        evaluacionesActivasTotal += evDef;
        notasPendientesTotal += notasPend;
        if (pondDef < 99.99) {
            ++cursosPonderacionIncompleta;
        }

        Json promJson = nullptr;
        if (!f["promedio"].is_null()) {
            const double pVal = f["promedio"].as<double>();
            promJson = redondear2(pVal);
            sumaPromCursosActivos += pVal;
            ++cursosActivosConProm;
        }

        cursosActivosJson.push_back({
            {"id_curso", idCurso},
            {"paralelo", f["paralelo"].as<int>()},
            {"id_asignatura", BaseDatos::texto(f["id_asignatura"])},
            {"nombre_asignatura", BaseDatos::texto(f["nombre_asignatura"])},
            {"id_periodo", f["id_periodo"].as<int>()},
            {"periodo", textoPeriodo(BaseDatos::texto(f["fecha_inicio_periodo"]), f["semestre"].as<int>())},
            {"inscritos", f["inscritos"].as<int>()},
            {"en_curso", enCurso},
            {"bajo_cuatro", f["bajo_cuatro"].as<int>()},
            {"promedio", promJson},
            {"evaluaciones_definidas", evDef},
            {"ponderacion_definida", redondear1(pondDef)},
            {"notas_esperadas", notasEsp},
            {"notas_registradas", notasReg},
            {"notas_pendientes", notasPend}
        });
    }

    // 3. Estudiantes en riesgo en los cursos activos del docente
    const auto filasAlertas = tx.exec(
        CTE_BASE + R"SQL(
            SELECT
                x.id_inscripcion,
                c.id_curso,
                c.paralelo,
                a.id_asignatura,
                a.nombre AS nombre_asignatura,
                p.fecha_inicio::text AS fecha_inicio_periodo,
                p.semestre,
                e.rut AS rut_estudiante,
                CONCAT_WS(' ', e.nombres, e.apellido_paterno, e.apellido_materno) AS nombre_estudiante,
                x.promedio::double precision AS promedio,
                x.ponderacion_evaluada::double precision AS ponderacion_evaluada,
                x.evaluaciones_calificadas,
                x.intentos_previos,
                COALESCE(ec.evaluaciones_definidas, 0) AS evaluaciones_definidas
            FROM insc x
            JOIN academia.curso c
                ON c.id_curso = x.id_curso
            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura
            JOIN academia.periodo_academico p
                ON p.id_periodo = c.id_periodo
            JOIN academia.estudiante e
                ON e.rut = x.rut_estudiante
            LEFT JOIN ev_curso ec
                ON ec.id_curso = c.id_curso
            WHERE c.rut_funcionario = $1
              AND c.estado = TRUE
              AND x.estado_inscripcion = 'En curso'
            ORDER BY x.promedio ASC NULLS LAST, x.intentos_previos DESC, e.apellido_paterno
        )SQL",
        pqxx::params{rutDocente}
    );

    Json alertasJson = Json::array();
    int alertasAltas = 0;

    for (const auto& f : filasAlertas) {
        std::optional<double> prom;
        if (!f["promedio"].is_null()) {
            prom = f["promedio"].as<double>();
        }
        const int intentos = f["intentos_previos"].as<int>();
        const int evCalif = f["evaluaciones_calificadas"].as<int>();
        const int evDef = f["evaluaciones_definidas"].as<int>();

        const auto evRiesgo = evaluarRiesgoEstudiante(prom, intentos, evCalif, evDef);
        if (evRiesgo.severidad == "ninguna") {
            continue;
        }
        if (evRiesgo.severidad == "alta") {
            ++alertasAltas;
        }

        alertasJson.push_back({
            {"id_inscripcion", f["id_inscripcion"].as<int>()},
            {"id_curso", f["id_curso"].as<int>()},
            {"paralelo", f["paralelo"].as<int>()},
            {"id_asignatura", BaseDatos::texto(f["id_asignatura"])},
            {"nombre_asignatura", BaseDatos::texto(f["nombre_asignatura"])},
            {"periodo", textoPeriodo(BaseDatos::texto(f["fecha_inicio_periodo"]), f["semestre"].as<int>())},
            {"rut_estudiante", BaseDatos::texto(f["rut_estudiante"])},
            {"nombre_estudiante", BaseDatos::texto(f["nombre_estudiante"])},
            {"promedio", prom.has_value() ? Json(redondear2(*prom)) : Json(nullptr)},
            {"ponderacion_evaluada", redondear1(f["ponderacion_evaluada"].as<double>())},
            {"intentos_previos", intentos},
            {"severidad", evRiesgo.severidad},
            {"motivos", evRiesgo.motivos}
        });
    }

    std::sort(
        alertasJson.begin(),
        alertasJson.end(),
        [](const Json& a, const Json& b) {
            const int sa = a.value("severidad", "") == "alta" ? 0 : 1;
            const int sb = b.value("severidad", "") == "alta" ? 0 : 1;
            if (sa != sb) return sa < sb;
            const double pa = a["promedio"].is_number() ? a["promedio"].get<double>() : 9.99;
            const double pb = b["promedio"].is_number() ? b["promedio"].get<double>() : 9.99;
            if (pa != pb) return pa < pb;
            return a.value("intentos_previos", 0) > b.value("intentos_previos", 0);
        }
    );

    // 4. Evaluaciones de cursos activos con calificaciones pendientes
    const auto filasEvPend = tx.exec(
        R"SQL(
            WITH en_curso_por_curso AS (
                SELECT
                    i.id_curso,
                    COUNT(*)::integer AS estudiantes_en_curso
                FROM academia.inscripcion_academica i
                WHERE i.resultado_academico IS NULL
                  AND i.fecha_retiro IS NULL
                GROUP BY i.id_curso
            ),
            calif_por_ev AS (
                SELECT
                    re.id_evaluacion,
                    COUNT(re.calificacion)::integer AS calificadas
                FROM academia.resultado_evaluacion re
                JOIN academia.inscripcion_academica i
                    ON i.id_inscripcion = re.id_inscripcion
                WHERE re.calificacion IS NOT NULL
                  AND i.resultado_academico IS NULL
                  AND i.fecha_retiro IS NULL
                GROUP BY re.id_evaluacion
            )
            SELECT
                ev.id_evaluacion,
                ev.nombre AS nombre_evaluacion,
                ev.tipo_evaluacion,
                ev.fecha_inicio::text AS fecha_inicio,
                ev.fecha_fin::text AS fecha_fin,
                ev.ponderacion::double precision AS ponderacion,
                c.id_curso,
                c.paralelo,
                a.id_asignatura,
                a.nombre AS nombre_asignatura,
                COALESCE(ec.estudiantes_en_curso, 0) AS estudiantes_en_curso,
                COALESCE(ce.calificadas, 0) AS calificadas
            FROM academia.evaluacion ev
            JOIN academia.curso c
                ON c.id_curso = ev.id_curso
            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura
            LEFT JOIN en_curso_por_curso ec
                ON ec.id_curso = c.id_curso
            LEFT JOIN calif_por_ev ce
                ON ce.id_evaluacion = ev.id_evaluacion
            WHERE c.rut_funcionario = $1
              AND c.estado = TRUE
            ORDER BY ev.fecha_fin ASC, a.nombre, ev.nombre
        )SQL",
        pqxx::params{rutDocente}
    );

    Json evaluacionesPendientesJson = Json::array();
    for (const auto& f : filasEvPend) {
        const int totalEst = f["estudiantes_en_curso"].as<int>();
        const int calificadas = f["calificadas"].as<int>();
        const int pendientes = std::max(0, totalEst - calificadas);
        if (totalEst == 0 || pendientes == 0) {
            continue;
        }
        const double avance = totalEst > 0
            ? redondear1(100.0 * static_cast<double>(calificadas) / static_cast<double>(totalEst))
            : 100.0;

        evaluacionesPendientesJson.push_back({
            {"id_evaluacion", f["id_evaluacion"].as<int>()},
            {"nombre", BaseDatos::texto(f["nombre_evaluacion"])},
            {"tipo_evaluacion", BaseDatos::texto(f["tipo_evaluacion"])},
            {"fecha_inicio", BaseDatos::texto(f["fecha_inicio"])},
            {"fecha_fin", BaseDatos::texto(f["fecha_fin"])},
            {"ponderacion", redondear1(f["ponderacion"].as<double>())},
            {"id_curso", f["id_curso"].as<int>()},
            {"paralelo", f["paralelo"].as<int>()},
            {"id_asignatura", BaseDatos::texto(f["id_asignatura"])},
            {"nombre_asignatura", BaseDatos::texto(f["nombre_asignatura"])},
            {"estudiantes_en_curso", totalEst},
            {"calificadas", calificadas},
            {"pendientes", pendientes},
            {"avance_pct", avance}
        });
    }

    tx.commit();

    const Json promedioActivos = cursosActivosConProm > 0
        ? Json(redondear2(sumaPromCursosActivos / static_cast<double>(cursosActivosConProm)))
        : Json(nullptr);

    return {
        {"docente", docenteJson},
        {"kpis", {
            {"cursos_activos", cursosActivosCount},
            {"cursos_totales", cursosTotales},
            {"estudiantes_en_curso", estudiantesEnCursoTotal},
            {"evaluaciones_activas", evaluacionesActivasTotal},
            {"notas_pendientes", notasPendientesTotal},
            {"promedio_cursos_activos", promedioActivos},
            {"estudiantes_en_riesgo", alertasJson.size()},
            {"alertas_altas", alertasAltas},
            {"cursos_ponderacion_incompleta", cursosPonderacionIncompleta}
        }},
        {"cursos_activos", cursosActivosJson},
        {"alertas_riesgo", alertasJson},
        {"evaluaciones_pendientes", evaluacionesPendientesJson}
    };
}

// ==================================================
// INDICADORES DE RENDIMIENTO Y RIESGO
// ==================================================

Json GestorDashboardDocente::indicadoresRendimiento(
    const std::optional<std::string>& rutDocenteCrudo,
    const std::optional<int>& idPeriodo,
    const std::optional<int>& idCurso
) const {
    std::optional<std::string> rutDocente;
    if (rutDocenteCrudo.has_value()) {
        rutDocente = normalizarRutDocente(*rutDocenteCrudo);
    }

    BaseDatos bd;
    auto conexion = bd.conectar();
    pqxx::read_transaction tx(conexion);

    // Verificar propiedad del curso cuando se filtra por idCurso como Docente
    if (idCurso.has_value()) {
        const auto check = tx.exec(
            "SELECT c.id_curso, c.rut_funcionario FROM academia.curso c WHERE c.id_curso = $1::integer",
            pqxx::params{*idCurso}
        );
        if (check.empty()) {
            throw NoEncontrado("El curso solicitado no existe.");
        }
        if (rutDocente.has_value()) {
            const std::string dueno = ValidadorRut::normalizar(BaseDatos::texto(check[0]["rut_funcionario"]));
            if (dueno != *rutDocente) {
                throw AccesoDenegado("Solo puedes consultar indicadores de los cursos que dictas.");
            }
        }
    }

    // 1. Periodos para selector
    const Json periodos = BaseDatos::resultadoAJson(
        tx.exec(R"SQL(
            SELECT
                p.id_periodo,
                p.fecha_inicio::text AS fecha_inicio,
                p.semestre
            FROM academia.periodo_academico p
            ORDER BY p.fecha_inicio DESC, p.semestre DESC
        )SQL")
    );

    // 2. Lista de cursos disponibles para selector (respetando alcance y periodo)
    const auto filasCursosFiltro = tx.exec(
        R"SQL(
            SELECT
                c.id_curso,
                c.paralelo,
                c.estado AS curso_activo,
                a.id_asignatura,
                a.nombre AS nombre_asignatura,
                p.id_periodo,
                p.fecha_inicio::text AS fecha_inicio_periodo,
                p.semestre,
                CONCAT_WS(' ', f.nombres, f.apellido_paterno, f.apellido_materno) AS nombre_docente
            FROM academia.curso c
            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura
            JOIN academia.periodo_academico p
                ON p.id_periodo = c.id_periodo
            LEFT JOIN academia.funcionario f
                ON f.rut = c.rut_funcionario
            WHERE ($1::varchar IS NULL OR c.rut_funcionario = $1::varchar)
              AND ($2::integer IS NULL OR c.id_periodo = $2::integer)
            ORDER BY c.estado DESC, p.fecha_inicio DESC, a.nombre, c.paralelo
        )SQL",
        pqxx::params{rutDocente, idPeriodo}
    );

    Json cursosFiltroJson = Json::array();
    for (const auto& f : filasCursosFiltro) {
        cursosFiltroJson.push_back({
            {"id_curso", f["id_curso"].as<int>()},
            {"paralelo", f["paralelo"].as<int>()},
            {"curso_activo", !f["curso_activo"].is_null() && f["curso_activo"].as<bool>()},
            {"id_asignatura", BaseDatos::texto(f["id_asignatura"])},
            {"nombre_asignatura", BaseDatos::texto(f["nombre_asignatura"])},
            {"id_periodo", f["id_periodo"].as<int>()},
            {"periodo", textoPeriodo(BaseDatos::texto(f["fecha_inicio_periodo"]), f["semestre"].as<int>())},
            {"nombre_docente", BaseDatos::texto(f["nombre_docente"])}
        });
    }

    // 3. Indicadores agregados por curso
    const auto filasCursos = tx.exec(
        CTE_BASE + R"SQL(
            SELECT
                c.id_curso,
                c.paralelo,
                c.estado AS curso_activo,
                a.id_asignatura,
                a.nombre AS nombre_asignatura,
                p.id_periodo,
                p.fecha_inicio::text AS fecha_inicio_periodo,
                p.semestre,
                CONCAT_WS(' ', f.nombres, f.apellido_paterno, f.apellido_materno) AS nombre_docente,
                COALESCE(ec.evaluaciones_definidas, 0) AS evaluaciones_definidas,
                COALESCE(ec.ponderacion_definida, 0)::double precision AS ponderacion_definida,
                COUNT(x.id_inscripcion)::integer AS inscritos,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Aprobado')::integer AS aprobados,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Reprobado')::integer AS reprobados,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Retirado')::integer AS retirados,
                COUNT(*) FILTER (WHERE x.estado_inscripcion = 'En curso')::integer AS en_curso,
                ROUND(
                    100.0 * COUNT(*) FILTER (WHERE x.estado_inscripcion = 'Aprobado')
                    / NULLIF(
                        COUNT(*) FILTER (WHERE x.estado_inscripcion IN ('Aprobado', 'Reprobado')),
                        0
                    ),
                    1
                )::double precision AS tasa_aprobacion,
                ROUND(
                    (AVG(x.promedio) FILTER (WHERE x.estado_inscripcion <> 'Retirado'))::numeric,
                    2
                )::double precision AS promedio,
                ROUND(
                    (AVG(x.ponderacion_evaluada) FILTER (WHERE x.estado_inscripcion <> 'Retirado'))::numeric,
                    1
                )::double precision AS ponderacion_promedio_evaluada,
                COUNT(*) FILTER (
                    WHERE x.estado_inscripcion = 'En curso' AND x.promedio < 4.0
                )::integer AS riesgo_alto,
                COUNT(*) FILTER (
                    WHERE x.estado_inscripcion = 'En curso'
                      AND (
                          (x.promedio >= 4.0 AND x.promedio < 4.5)
                          OR (x.intentos_previos >= 1 AND (x.promedio IS NULL OR x.promedio >= 4.0))
                      )
                )::integer AS riesgo_preventivo
            FROM academia.curso c
            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura
            JOIN academia.periodo_academico p
                ON p.id_periodo = c.id_periodo
            LEFT JOIN academia.funcionario f
                ON f.rut = c.rut_funcionario
            LEFT JOIN insc x
                ON x.id_curso = c.id_curso
            LEFT JOIN ev_curso ec
                ON ec.id_curso = c.id_curso
            WHERE ($1::varchar IS NULL OR c.rut_funcionario = $1::varchar)
              AND ($2::integer IS NULL OR c.id_periodo = $2::integer)
              AND ($3::integer IS NULL OR c.id_curso = $3::integer)
            GROUP BY
                c.id_curso, a.id_asignatura, p.id_periodo, f.rut,
                ec.evaluaciones_definidas, ec.ponderacion_definida
            ORDER BY c.estado DESC, p.fecha_inicio DESC, a.nombre, c.paralelo
        )SQL",
        pqxx::params{rutDocente, idPeriodo, idCurso}
    );

    Json cursosIndicadoresJson = Json::array();
    int totalInscritos = 0;
    int totalAprob = 0;
    int totalReprob = 0;
    int totalRet = 0;
    int totalEnCurso = 0;

    for (const auto& f : filasCursos) {
        const int ins = f["inscritos"].as<int>();
        const int ap = f["aprobados"].as<int>();
        const int rp = f["reprobados"].as<int>();
        const int rt = f["retirados"].as<int>();
        const int ec = f["en_curso"].as<int>();
        const int rAlto = f["riesgo_alto"].as<int>();
        const int rPrev = f["riesgo_preventivo"].as<int>();

        totalInscritos += ins;
        totalAprob += ap;
        totalReprob += rp;
        totalRet += rt;
        totalEnCurso += ec;

        const double pctRiesgo = ec > 0
            ? redondear1(100.0 * static_cast<double>(rAlto + rPrev) / static_cast<double>(ec))
            : 0.0;

        cursosIndicadoresJson.push_back({
            {"id_curso", f["id_curso"].as<int>()},
            {"paralelo", f["paralelo"].as<int>()},
            {"curso_activo", !f["curso_activo"].is_null() && f["curso_activo"].as<bool>()},
            {"id_asignatura", BaseDatos::texto(f["id_asignatura"])},
            {"nombre_asignatura", BaseDatos::texto(f["nombre_asignatura"])},
            {"id_periodo", f["id_periodo"].as<int>()},
            {"periodo", textoPeriodo(BaseDatos::texto(f["fecha_inicio_periodo"]), f["semestre"].as<int>())},
            {"nombre_docente", BaseDatos::texto(f["nombre_docente"])},
            {"evaluaciones_definidas", f["evaluaciones_definidas"].as<int>()},
            {"ponderacion_definida", redondear1(f["ponderacion_definida"].as<double>())},
            {"inscritos", ins},
            {"aprobados", ap},
            {"reprobados", rp},
            {"retirados", rt},
            {"en_curso", ec},
            {"tasa_aprobacion", f["tasa_aprobacion"].is_null() ? Json(nullptr) : Json(redondear1(f["tasa_aprobacion"].as<double>()))},
            {"promedio", f["promedio"].is_null() ? Json(nullptr) : Json(redondear2(f["promedio"].as<double>()))},
            {"ponderacion_promedio_evaluada", f["ponderacion_promedio_evaluada"].is_null() ? Json(nullptr) : Json(redondear1(f["ponderacion_promedio_evaluada"].as<double>()))},
            {"riesgo_alto", rAlto},
            {"riesgo_preventivo", rPrev},
            {"porcentaje_riesgo", pctRiesgo}
        });
    }

    // 4. Detalle de inscripciones para distribucion de notas, alertas de riesgo y nomina de curso
    const auto filasDetalle = tx.exec(
        CTE_BASE + R"SQL(
            SELECT
                x.id_inscripcion,
                c.id_curso,
                c.paralelo,
                c.estado AS curso_activo,
                a.id_asignatura,
                a.nombre AS nombre_asignatura,
                p.fecha_inicio::text AS fecha_inicio_periodo,
                p.semestre,
                e.rut AS rut_estudiante,
                CONCAT_WS(' ', e.nombres, e.apellido_paterno, e.apellido_materno) AS nombre_estudiante,
                x.estado_inscripcion,
                x.promedio::double precision AS promedio,
                x.ponderacion_evaluada::double precision AS ponderacion_evaluada,
                x.evaluaciones_calificadas,
                x.intentos_previos,
                COALESCE(ec.evaluaciones_definidas, 0) AS evaluaciones_definidas
            FROM insc x
            JOIN academia.curso c
                ON c.id_curso = x.id_curso
            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura
            JOIN academia.periodo_academico p
                ON p.id_periodo = c.id_periodo
            JOIN academia.estudiante e
                ON e.rut = x.rut_estudiante
            LEFT JOIN ev_curso ec
                ON ec.id_curso = c.id_curso
            WHERE ($1::varchar IS NULL OR c.rut_funcionario = $1::varchar)
              AND ($2::integer IS NULL OR c.id_periodo = $2::integer)
              AND ($3::integer IS NULL OR c.id_curso = $3::integer)
            ORDER BY e.apellido_paterno, e.apellido_materno, e.nombres
        )SQL",
        pqxx::params{rutDocente, idPeriodo, idCurso}
    );

    int tramoMenor3 = 0;
    int tramo3a39 = 0;
    int tramo4a49 = 0;
    int tramo5a59 = 0;
    int tramo6a7 = 0;
    int sinNotas = 0;

    double sumaPromGlobal = 0.0;
    int countPromGlobal = 0;
    double sumaPondGlobal = 0.0;
    int countPondGlobal = 0;

    int riesgoAltoTotal = 0;
    int riesgoPreventivoTotal = 0;

    Json alertasRiesgoJson = Json::array();
    Json estudiantesCursoJson = Json::array();

    for (const auto& f : filasDetalle) {
        const std::string estInsc = BaseDatos::texto(f["estado_inscripcion"]);
        std::optional<double> prom;
        if (!f["promedio"].is_null()) {
            prom = f["promedio"].as<double>();
        }
        const double pondEval = f["ponderacion_evaluada"].as<double>();
        const int intentos = f["intentos_previos"].as<int>();
        const int evCalif = f["evaluaciones_calificadas"].as<int>();
        const int evDef = f["evaluaciones_definidas"].as<int>();
        const bool cursoActivo = !f["curso_activo"].is_null() && f["curso_activo"].as<bool>();

        if (estInsc != "Retirado") {
            sumaPondGlobal += pondEval;
            ++countPondGlobal;
            if (prom.has_value()) {
                sumaPromGlobal += *prom;
                ++countPromGlobal;
                if (*prom < 3.0) ++tramoMenor3;
                else if (*prom < 4.0) ++tramo3a39;
                else if (*prom < 5.0) ++tramo4a49;
                else if (*prom < 6.0) ++tramo5a59;
                else ++tramo6a7;
            } else {
                ++sinNotas;
            }
        }

        EvaluacionRiesgo evRiesgo;
        if (estInsc == "En curso") {
            evRiesgo = evaluarRiesgoEstudiante(prom, intentos, evCalif, evDef);
            if (evRiesgo.severidad == "alta") {
                ++riesgoAltoTotal;
            } else if (evRiesgo.severidad == "media") {
                ++riesgoPreventivoTotal;
            }
            if (evRiesgo.severidad != "ninguna") {
                alertasRiesgoJson.push_back({
                    {"id_inscripcion", f["id_inscripcion"].as<int>()},
                    {"id_curso", f["id_curso"].as<int>()},
                    {"paralelo", f["paralelo"].as<int>()},
                    {"curso_activo", cursoActivo},
                    {"id_asignatura", BaseDatos::texto(f["id_asignatura"])},
                    {"nombre_asignatura", BaseDatos::texto(f["nombre_asignatura"])},
                    {"periodo", textoPeriodo(BaseDatos::texto(f["fecha_inicio_periodo"]), f["semestre"].as<int>())},
                    {"rut_estudiante", BaseDatos::texto(f["rut_estudiante"])},
                    {"nombre_estudiante", BaseDatos::texto(f["nombre_estudiante"])},
                    {"promedio", prom.has_value() ? Json(redondear2(*prom)) : Json(nullptr)},
                    {"ponderacion_evaluada", redondear1(pondEval)},
                    {"evaluaciones_calificadas", evCalif},
                    {"intentos_previos", intentos},
                    {"severidad", evRiesgo.severidad},
                    {"motivos", evRiesgo.motivos}
                });
            }
        }

        if (idCurso.has_value()) {
            estudiantesCursoJson.push_back({
                {"id_inscripcion", f["id_inscripcion"].as<int>()},
                {"rut_estudiante", BaseDatos::texto(f["rut_estudiante"])},
                {"nombre_estudiante", BaseDatos::texto(f["nombre_estudiante"])},
                {"estado_inscripcion", estInsc},
                {"promedio", prom.has_value() ? Json(redondear2(*prom)) : Json(nullptr)},
                {"ponderacion_evaluada", redondear1(pondEval)},
                {"evaluaciones_calificadas", evCalif},
                {"intentos_previos", intentos},
                {"severidad_riesgo", evRiesgo.severidad}
            });
        }
    }

    std::sort(
        alertasRiesgoJson.begin(),
        alertasRiesgoJson.end(),
        [](const Json& a, const Json& b) {
            const int sa = a.value("severidad", "") == "alta" ? 0 : 1;
            const int sb = b.value("severidad", "") == "alta" ? 0 : 1;
            if (sa != sb) return sa < sb;
            const double pa = a["promedio"].is_number() ? a["promedio"].get<double>() : 9.99;
            const double pb = b["promedio"].is_number() ? b["promedio"].get<double>() : 9.99;
            if (pa != pb) return pa < pb;
            return a.value("intentos_previos", 0) > b.value("intentos_previos", 0);
        }
    );

    tx.commit();

    const int cerrados = totalAprob + totalReprob;
    const Json tasaAprobGlobal = cerrados > 0
        ? Json(redondear1(100.0 * static_cast<double>(totalAprob) / static_cast<double>(cerrados)))
        : Json(nullptr);
    const Json promGlobal = countPromGlobal > 0
        ? Json(redondear2(sumaPromGlobal / static_cast<double>(countPromGlobal)))
        : Json(nullptr);
    const Json pondGlobal = countPondGlobal > 0
        ? Json(redondear1(sumaPondGlobal / static_cast<double>(countPondGlobal)))
        : Json(nullptr);

    const Json distribucion = Json::array({
        {{"tramo", "1,0 - 2,9"}, {"cantidad", tramoMenor3}, {"tipo", "riesgo"}},
        {{"tramo", "3,0 - 3,9"}, {"cantidad", tramo3a39}, {"tipo", "riesgo"}},
        {{"tramo", "4,0 - 4,9"}, {"cantidad", tramo4a49}, {"tipo", "regular"}},
        {{"tramo", "5,0 - 5,9"}, {"cantidad", tramo5a59}, {"tipo", "bueno"}},
        {{"tramo", "6,0 - 7,0"}, {"cantidad", tramo6a7}, {"tipo", "destacado"}},
        {{"tramo", "Sin notas"}, {"cantidad", sinNotas}, {"tipo", "pendiente"}}
    });

    return {
        {"alcance", rutDocente.has_value() ? "docente" : "institucional"},
        {"id_periodo", idPeriodo.has_value() ? Json(*idPeriodo) : Json(nullptr)},
        {"id_curso", idCurso.has_value() ? Json(*idCurso) : Json(nullptr)},
        {"periodos", periodos},
        {"cursos_filtro", cursosFiltroJson},
        {"kpis", {
            {"cursos", cursosIndicadoresJson.size()},
            {"inscritos", totalInscritos},
            {"en_curso", totalEnCurso},
            {"aprobados", totalAprob},
            {"reprobados", totalReprob},
            {"retirados", totalRet},
            {"tasa_aprobacion", tasaAprobGlobal},
            {"promedio_general", promGlobal},
            {"ponderacion_promedio_evaluada", pondGlobal},
            {"riesgo_alto", riesgoAltoTotal},
            {"riesgo_preventivo", riesgoPreventivoTotal},
            {"total_alertas", alertasRiesgoJson.size()}
        }},
        {"distribucion_notas", distribucion},
        {"cursos", cursosIndicadoresJson},
        {"estudiantes_riesgo", alertasRiesgoJson},
        {"estudiantes_curso", estudiantesCursoJson}
    };
}
