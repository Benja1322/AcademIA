#include "indicadores/RepositorioIndicadores.hpp"

#include "db/BaseDatos.h"
#include "seguridad_academica/AlcanceCarrera.hpp"

#include <pqxx/pqxx>


namespace {

    using Json = nlohmann::json;

    // ==============================================
    // ESTUDIANTES E INSCRIPCIONES DEL ALCANCE
    // ==============================================

    const std::string CTE =
        "WITH todos AS ("
        "SELECT e.rut, e.estado, " +
        AlcanceCarrera::sqlCarreraEstudiante("e.rut") +
        " AS id_carrera FROM academia.estudiante e"
        ")" +
        R"SQL(,
        est AS (
            SELECT t.*
            FROM todos t
            WHERE $1::int[] IS NULL
               OR t.id_carrera = ANY($1::int[])
        ),
        notas AS (
            SELECT
                re.id_inscripcion,
                SUM(re.calificacion * ev.ponderacion) /
                    NULLIF(SUM(ev.ponderacion), 0) AS promedio
            FROM academia.resultado_evaluacion re
            JOIN academia.evaluacion ev
                ON ev.id_evaluacion = re.id_evaluacion
            WHERE re.calificacion IS NOT NULL
            GROUP BY re.id_inscripcion
        ),
        insc AS (
            SELECT
                i.id_inscripcion,
                i.rut_estudiante,
                i.id_curso,
                est.id_carrera,
                c.id_asignatura,
                c.id_periodo,
                CASE
                    WHEN i.resultado_academico = 'Aprobado'
                        THEN 'Aprobado'
                    WHEN i.resultado_academico = 'Reprobado'
                        THEN 'Reprobado'
                    WHEN i.resultado_academico = 'Retirado'
                      OR i.fecha_retiro IS NOT NULL
                        THEN 'Retirado'
                    ELSE 'En curso'
                END AS estado,
                n.promedio
            FROM academia.inscripcion_academica i
            JOIN est
                ON est.rut = i.rut_estudiante
            JOIN academia.curso c
                ON c.id_curso = i.id_curso
            LEFT JOIN notas n
                ON n.id_inscripcion = i.id_inscripcion
        )
    )SQL";

    // ==============================================
    // METRICAS DE RENDIMIENTO (sobre "x" = insc)
    // ==============================================

    const std::string RENDIMIENTO = R"SQL(
        COUNT(*) FILTER (
            WHERE x.estado = 'Aprobado'
        )::int AS aprobados,
        COUNT(*) FILTER (
            WHERE x.estado = 'Reprobado'
        )::int AS reprobados,
        COUNT(*) FILTER (
            WHERE x.estado = 'Retirado'
        )::int AS retirados,
        COUNT(*) FILTER (
            WHERE x.estado = 'En curso'
        )::int AS en_curso,
        ROUND(
            100.0 * COUNT(*) FILTER (
                WHERE x.estado = 'Aprobado'
            ) / NULLIF(COUNT(*) FILTER (
                WHERE x.estado IN ('Aprobado', 'Reprobado')
            ), 0),
            1
        )::float8 AS tasa_aprobacion,
        ROUND(
            AVG(x.promedio) FILTER (
                WHERE x.estado <> 'Retirado'
            ),
            2
        )::float8 AS promedio,
        COUNT(*) FILTER (
            WHERE x.estado = 'En curso'
              AND x.promedio < 4.0
        )::int AS en_riesgo,
        COUNT(*) FILTER (
            WHERE x.estado = 'En curso'
              AND x.promedio IS NULL
        )::int AS en_curso_sin_notas
    )SQL";
}


Json RepositorioIndicadores::consultar(
    const std::optional<std::string>& carreras
) const {

    BaseDatos baseDatos;

    auto conexion = baseDatos.conectar();

    pqxx::read_transaction transaccion(conexion);

    const auto filas = [&](const std::string& sql) {

        return BaseDatos::resultadoAJson(
            transaccion.exec(
                CTE + sql,
                pqxx::params{carreras}
            )
        );
    };

    Json datos;

    // ------------------------------------------
    // TOTALES
    // ------------------------------------------

    datos["totales"] = filas(
        "SELECT "
        "(SELECT COUNT(*)::int FROM academia.carrera k "
        " WHERE k.estado AND ($1::int[] IS NULL "
        " OR k.id_carrera = ANY($1::int[]))) "
        "AS carreras_activas, "
        "(SELECT COUNT(*)::int FROM est) AS estudiantes, "
        "(SELECT COUNT(*)::int FROM est WHERE est.estado) "
        "AS estudiantes_activos, "
        // Sin malla no hay carrera propia: con alcance, se
        // cuentan los que cursan alguna asignatura de las
        // mallas de esas carreras. Sin alcance, todos.
        "(SELECT COUNT(*)::int FROM todos t "
        " WHERE t.estado AND t.id_carrera IS NULL "
        " AND ($1::int[] IS NULL OR EXISTS (SELECT 1 "
        " FROM academia.inscripcion_academica si "
        " JOIN academia.curso c ON c.id_curso = si.id_curso "
        " WHERE si.rut_estudiante = t.rut AND " +
        AlcanceCarrera::sqlAsignatura("c.id_asignatura", "$1") +
        "))) AS estudiantes_sin_malla, "
        "(SELECT COUNT(*)::int FROM todos t "
        " WHERE t.estado AND t.id_carrera IS NULL) "
        "AS estudiantes_sin_malla_institucion, "
        "(SELECT COUNT(DISTINCT cf.rut_funcionario)::int "
        " FROM academia.carrera_funcionario cf "
        " JOIN academia.funcionario f "
        " ON f.rut = cf.rut_funcionario "
        " WHERE f.estado "
        " AND LOWER(TRIM(cf.cargo)) = 'docente' "
        " AND ($1::int[] IS NULL "
        " OR cf.id_carrera = ANY($1::int[]))) AS docentes, "
        "(SELECT COUNT(*)::int FROM academia.curso c "
        " WHERE c.estado AND ($1::int[] IS NULL OR " +
        AlcanceCarrera::sqlCurso("$1", "NULL") +
        ")) AS cursos_activos"
    ).at(0);

    // ------------------------------------------
    // RENDIMIENTO GLOBAL
    // ------------------------------------------

    datos["rendimiento"] = filas(
        "SELECT " + RENDIMIENTO + " FROM insc x"
    ).at(0);

    // ------------------------------------------
    // TRAYECTORIAS POR ESTADO
    // ------------------------------------------

    datos["trayectorias"] = filas(R"SQL(
        SELECT
            em.estado,
            COUNT(*)::int AS cantidad
        FROM academia.estudiante_malla em
        JOIN academia.malla_curricular m
            ON m.id_malla = em.id_malla
        WHERE $1::int[] IS NULL
           OR m.id_carrera = ANY($1::int[])
        GROUP BY em.estado
        ORDER BY cantidad DESC, em.estado
    )SQL");

    // ------------------------------------------
    // COMPARACION POR CARRERA
    // ------------------------------------------

    datos["por_carrera"] = filas(
        "SELECT k.id_carrera, k.nombre, k.estado AS activa, "
        "(SELECT COUNT(*)::int FROM est "
        " WHERE est.id_carrera = k.id_carrera "
        " AND est.estado) AS estudiantes_activos, "
        "r.* FROM academia.carrera k "
        "LEFT JOIN LATERAL (SELECT " + RENDIMIENTO +
        " FROM insc x WHERE x.id_carrera = k.id_carrera) r "
        "ON TRUE "
        "WHERE $1::int[] IS NULL "
        "OR k.id_carrera = ANY($1::int[]) "
        "ORDER BY k.nombre, k.id_carrera"
    );

    // ------------------------------------------
    // EVOLUCION POR PERIODO
    // ------------------------------------------

    datos["por_periodo"] = filas(
        "SELECT p.id_periodo, "
        "p.fecha_inicio::text AS fecha_inicio, "
        "p.semestre, " + RENDIMIENTO +
        " FROM insc x "
        "JOIN academia.periodo_academico p "
        "ON p.id_periodo = x.id_periodo "
        "GROUP BY p.id_periodo "
        "ORDER BY p.fecha_inicio, p.semestre"
    );

    // ------------------------------------------
    // ASIGNATURAS CON MAYOR REPROBACION
    // ------------------------------------------

    datos["asignaturas_criticas"] = filas(
        "SELECT a.id_asignatura, a.nombre, " + RENDIMIENTO +
        ", COUNT(*) FILTER (WHERE x.estado = 'Reprobado') + "
        "COUNT(*) FILTER (WHERE x.estado = 'En curso' "
        "AND x.promedio < 4.0) AS casos "
        "FROM insc x "
        "JOIN academia.asignatura a "
        "ON a.id_asignatura = x.id_asignatura "
        "GROUP BY a.id_asignatura "
        "HAVING COUNT(*) FILTER "
        "(WHERE x.estado = 'Reprobado') > 0 "
        "OR COUNT(*) FILTER (WHERE x.estado = 'En curso' "
        "AND x.promedio < 4.0) > 0 "
        "ORDER BY casos DESC, a.nombre "
        "LIMIT 10"
    );

    transaccion.commit();

    return datos;
}
