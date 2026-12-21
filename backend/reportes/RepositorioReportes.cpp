#include "reportes/RepositorioReportes.hpp"

#include "db/BaseDatos.h"
#include "seguridad_academica/AlcanceCarrera.hpp"

#include <pqxx/pqxx>

#include <string>


namespace {

    using Json = nlohmann::json;


    // ==============================================
    // SITUACION DE CADA INSCRIPCION
    // ==============================================

    const std::string CTE_BASE = R"SQL(
        WITH notas AS (
            SELECT
                re.id_inscripcion,
                SUM(re.calificacion * ev.ponderacion)
                    AS suma_ponderada,
                SUM(ev.ponderacion)
                    AS ponderacion_calificada,
                COUNT(*)
                    AS evaluaciones_calificadas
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
                    WHEN i.resultado_academico = 'Aprobado'
                        THEN 'Aprobado'
                    WHEN i.resultado_academico = 'Reprobado'
                        THEN 'Reprobado'
                    WHEN i.resultado_academico = 'Retirado'
                      OR i.fecha_retiro IS NOT NULL
                        THEN 'Retirado'
                    ELSE 'En curso'
                END AS estado_inscripcion,
                ROUND(
                    n.suma_ponderada /
                    NULLIF(n.ponderacion_calificada, 0),
                    2
                ) AS promedio,
                COALESCE(n.ponderacion_calificada, 0)
                    AS ponderacion_evaluada,
                COALESCE(n.evaluaciones_calificadas, 0)
                    AS evaluaciones_calificadas
            FROM academia.inscripcion_academica i
            LEFT JOIN notas n
                ON n.id_inscripcion = i.id_inscripcion
    )SQL";

    // Inscripciones "i" dentro del alcance recibido en los
    // marcadores indicados. Sin carreras, no restringe.
    std::string condicionInscripcion(
        const std::string& carreras,
        const std::string& docente
    ) {
        return
            "(" + carreras + "::int[] IS NULL OR " +
            AlcanceCarrera::sqlEstudiante(
                "i.rut_estudiante",
                carreras
            ) +
            " OR EXISTS (SELECT 1 FROM academia.curso ac "
            "WHERE ac.id_curso = i.id_curso "
            "AND ac.rut_funcionario = " + docente +
            "::varchar))";
    }

    // Inscripciones sin restriccion por carrera.
    const std::string CTE_INSCRIPCIONES =
        CTE_BASE + ") ";

    std::string cteInscripciones(
        const std::string& carreras,
        const std::string& docente
    ) {
        return CTE_BASE + " WHERE " +
            condicionInscripcion(carreras, docente) + ") ";
    }


    // ==============================================
    // INDICADORES AGREGADOS (sobre "x" = insc)
    // ==============================================

    const std::string METRICAS = R"SQL(
        COUNT(x.id_inscripcion) AS inscritos,
        COUNT(*) FILTER (
            WHERE x.estado_inscripcion = 'Aprobado'
        ) AS aprobados,
        COUNT(*) FILTER (
            WHERE x.estado_inscripcion = 'Reprobado'
        ) AS reprobados,
        COUNT(*) FILTER (
            WHERE x.estado_inscripcion = 'Retirado'
        ) AS retirados,
        COUNT(*) FILTER (
            WHERE x.estado_inscripcion = 'En curso'
        ) AS en_curso,
        ROUND(
            100.0 * COUNT(*) FILTER (
                WHERE x.estado_inscripcion = 'Aprobado'
            ) /
            NULLIF(
                COUNT(*) FILTER (
                    WHERE x.estado_inscripcion
                        IN ('Aprobado', 'Reprobado')
                ),
                0
            ),
            1
        ) AS tasa_aprobacion,
        ROUND(
            AVG(x.promedio) FILTER (
                WHERE x.estado_inscripcion <> 'Retirado'
            ),
            2
        ) AS promedio,
        COUNT(*) FILTER (
            WHERE x.estado_inscripcion = 'En curso'
              AND x.promedio < 4.0
        ) AS en_riesgo
    )SQL";


    const std::string COLUMNAS_CURSO = R"SQL(
        c.id_curso,
        c.paralelo,
        c.estado AS curso_activo,
        c.rut_funcionario,
        a.id_asignatura,
        a.nombre AS nombre_asignatura,
        p.id_periodo,
        p.fecha_inicio::text AS fecha_inicio_periodo,
        p.semestre,
        CONCAT_WS(
            ' ',
            f.nombres,
            f.apellido_paterno,
            f.apellido_materno
        ) AS nombre_docente
    )SQL";


    const std::string FROM_CURSOS = R"SQL(
        FROM academia.curso c
        JOIN academia.asignatura a
            ON a.id_asignatura = c.id_asignatura
        JOIN academia.periodo_academico p
            ON p.id_periodo = c.id_periodo
        LEFT JOIN academia.funcionario f
            ON f.rut = c.rut_funcionario
        LEFT JOIN insc x
            ON x.id_curso = c.id_curso
    )SQL";


    const std::string FILTROS = R"SQL(
        WHERE ($1::int IS NULL OR c.id_periodo = $1::int)
          AND ($2::varchar IS NULL
               OR c.rut_funcionario = $2::varchar)
    )SQL";


    // Cursos de la carrera ($3 carreras, $4 docente).
    const std::string FILTRO_CARRERA =
        " AND ($3::int[] IS NULL OR " +
        AlcanceCarrera::sqlLecturaCurso("$3", "$4") + ") ";

    const std::string GROUP_CURSO = R"SQL(
        GROUP BY
            c.id_curso,
            a.id_asignatura,
            p.id_periodo,
            f.rut
    )SQL";


    // Ejecutar una consulta de solo lectura.

    template <typename... Parametros>
    Json consultar(
        const std::string& sql,
        Parametros&&... parametros
    ) {

        BaseDatos baseDatos;

        auto conexion = baseDatos.conectar();

        pqxx::read_transaction transaccion(conexion);

        const pqxx::result resultado =
            transaccion.exec(
                sql,
                pqxx::params{
                    std::forward<Parametros>(parametros)...
                }
            );

        transaccion.commit();

        return BaseDatos::resultadoAJson(resultado);
    }

}


// ==================================================
// PERIODOS
// ==================================================

Json RepositorioReportes::periodos() const {

    return consultar(R"SQL(
        SELECT
            p.id_periodo,
            p.fecha_inicio::text AS fecha_inicio,
            p.semestre
        FROM academia.periodo_academico p
        ORDER BY p.fecha_inicio DESC, p.semestre DESC
    )SQL");
}


// ==================================================
// RESUMEN POR CURSO
// ==================================================

Json RepositorioReportes::resumenCursos(
    const std::optional<int>& idPeriodo,
    const std::optional<std::string>& rutDocente,
    const AlcanceReporte& alcance
) const {

    return consultar(
        cteInscripciones("$3", "$4") +
        "SELECT " + COLUMNAS_CURSO + ", " + METRICAS +
        FROM_CURSOS +
        FILTROS +
        FILTRO_CARRERA +
        GROUP_CURSO +
        " ORDER BY p.fecha_inicio DESC, a.nombre, c.paralelo",
        idPeriodo,
        rutDocente,
        alcance.carreras,
        alcance.docente
    );
}


// ==================================================
// TOTALES
// ==================================================

Json RepositorioReportes::totales(
    const std::optional<int>& idPeriodo,
    const std::optional<std::string>& rutDocente,
    const AlcanceReporte& alcance
) const {

    const Json filas = consultar(
        cteInscripciones("$3", "$4") +
        "SELECT COUNT(DISTINCT c.id_curso) AS cursos, " +
        METRICAS +
        " FROM academia.curso c"
        " LEFT JOIN insc x ON x.id_curso = c.id_curso " +
        FILTROS +
        FILTRO_CARRERA,
        idPeriodo,
        rutDocente,
        alcance.carreras,
        alcance.docente
    );

    return filas.empty() ? Json::object() : filas.at(0);
}


// ==================================================
// CURSO
// ==================================================

std::optional<Json> RepositorioReportes::curso(
    int idCurso,
    const AlcanceReporte& alcance
) const {

    const Json filas = consultar(
        cteInscripciones("$2", "$3") +
        "SELECT " + COLUMNAS_CURSO + ", " + METRICAS +
        FROM_CURSOS +
        " WHERE c.id_curso = $1::int " +
        GROUP_CURSO,
        idCurso,
        alcance.carreras,
        alcance.docente
    );

    if (filas.empty()) {
        return std::nullopt;
    }

    return filas.at(0);
}


// ==================================================
// ESTUDIANTES DE UN CURSO
// ==================================================

Json RepositorioReportes::estudiantesCurso(
    int idCurso,
    const AlcanceReporte& alcance
) const {

    return consultar(
        cteInscripciones("$2", "$3") + R"SQL(
        SELECT
            x.id_inscripcion,
            e.rut AS rut_estudiante,
            CONCAT_WS(
                ' ',
                e.nombres,
                e.apellido_paterno,
                e.apellido_materno
            ) AS nombre_estudiante,
            x.estado_inscripcion,
            x.promedio,
            x.ponderacion_evaluada,
            x.evaluaciones_calificadas,
            x.intentos_previos
        FROM insc x
        JOIN academia.estudiante e
            ON e.rut = x.rut_estudiante
        WHERE x.id_curso = $1::int
        ORDER BY
            e.apellido_paterno,
            e.apellido_materno,
            e.nombres
        )SQL",
        idCurso,
        alcance.carreras,
        alcance.docente
    );
}


// ==================================================
// EVALUACIONES DE UN CURSO
// ==================================================

Json RepositorioReportes::evaluacionesCurso(
    int idCurso,
    const AlcanceReporte& alcance
) const {

    return consultar(std::string(R"SQL(
        SELECT
            ev.id_evaluacion,
            ev.nombre,
            ev.tipo_evaluacion,
            ev.fecha_fin::text AS fecha_fin,
            ev.ponderacion,
            COUNT(re.calificacion) AS calificadas,
            ROUND(AVG(re.calificacion), 2) AS promedio,
            MIN(re.calificacion) AS nota_minima,
            MAX(re.calificacion) AS nota_maxima,
            COUNT(*) FILTER (
                WHERE re.calificacion < 4.0
            ) AS bajo_cuatro
        FROM academia.evaluacion ev
        LEFT JOIN academia.resultado_evaluacion re
            ON re.id_evaluacion = ev.id_evaluacion
           AND EXISTS (
                SELECT 1
                FROM academia.inscripcion_academica i
                WHERE i.id_inscripcion = re.id_inscripcion
                  AND )SQL") +
        condicionInscripcion("$2", "$3") + R"SQL(
           )
        WHERE ev.id_curso = $1::int
        GROUP BY ev.id_evaluacion
        ORDER BY ev.fecha_fin, ev.id_evaluacion
        )SQL",
        idCurso,
        alcance.carreras,
        alcance.docente
    );
}


// ==================================================
// ASIGNATURAS DE UN ESTUDIANTE
// ==================================================

Json RepositorioReportes::asignaturasEstudiante(
    const std::string& rutEstudiante
) const {

    return consultar(
        CTE_INSCRIPCIONES + R"SQL(
        SELECT
            x.id_inscripcion,
            a.id_asignatura,
            a.nombre AS nombre_asignatura,
            a.creditos,
            p.fecha_inicio::text AS fecha_inicio_periodo,
            p.semestre,
            c.paralelo,
            CONCAT_WS(
                ' ',
                f.nombres,
                f.apellido_paterno,
                f.apellido_materno
            ) AS nombre_docente,
            x.estado_inscripcion,
            x.promedio,
            x.ponderacion_evaluada,
            x.evaluaciones_calificadas,
            (
                SELECT COUNT(*)
                FROM academia.evaluacion ev
                WHERE ev.id_curso = c.id_curso
            ) AS total_evaluaciones
        FROM insc x
        JOIN academia.curso c
            ON c.id_curso = x.id_curso
        JOIN academia.asignatura a
            ON a.id_asignatura = c.id_asignatura
        JOIN academia.periodo_academico p
            ON p.id_periodo = c.id_periodo
        LEFT JOIN academia.funcionario f
            ON f.rut = c.rut_funcionario
        WHERE x.rut_estudiante = $1::varchar
        ORDER BY p.fecha_inicio DESC, a.nombre
        )SQL",
        rutEstudiante
    );
}
