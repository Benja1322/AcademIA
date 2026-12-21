#include "simulacion/RepositorioSimulacion.hpp"

#include "db/BaseDatos.h"

#include <pqxx/pqxx>

#include <cstddef>
#include <map>
#include <utility>


std::optional<ContextoSimulacion>
RepositorioSimulacion::obtenerContexto(
    const std::string& rutEstudiante
) const {

    BaseDatos baseDatos;

    auto conexion = baseDatos.conectar();

    pqxx::read_transaction transaccion(conexion);

    // ------------------------------------------
    // TRAYECTORIA ABIERTA
    // ------------------------------------------

    const auto trayectoria = transaccion.exec(R"SQL(
        SELECT
            m.id_malla,
            m.nombre,
            c.nombre AS nombre_carrera,
            m.cantidad_semestres,
            em.estado
        FROM academia.estudiante_malla em
        JOIN academia.malla_curricular m
            ON m.id_malla = em.id_malla
        JOIN academia.carrera c
            ON c.id_carrera = m.id_carrera
        WHERE em.rut_estudiante = $1
          AND em.fecha_termino IS NULL
        ORDER BY em.fecha_ingreso DESC
        LIMIT 1
    )SQL", pqxx::params{rutEstudiante});

    if (trayectoria.empty()) {
        return std::nullopt;
    }

    ContextoSimulacion contexto;

    contexto.idMalla = trayectoria[0][0].as<int>();
    contexto.nombreMalla = trayectoria[0][1].as<std::string>();
    contexto.nombreCarrera = trayectoria[0][2].as<std::string>();
    contexto.cantidadSemestres = trayectoria[0][3].as<int>();
    contexto.estadoTrayectoria = trayectoria[0][4].as<std::string>();

    // ------------------------------------------
    // RAMOS Y SITUACION DEL ESTUDIANTE
    // ------------------------------------------
    //
    // Un ramo esta aprobado segun la misma regla con que
    // PostgreSQL valida los prerrequisitos al inscribir:
    // resultado Aprobado en un curso cerrado.

    const auto ramos = transaccion.exec(R"SQL(
        SELECT
            rm.id_ramo,
            a.id_asignatura,
            a.nombre,
            a.creditos,
            rm.numero_semestre,
            rm.tipo_ramo,
            COALESCE(BOOL_OR(
                c.estado = FALSE
                AND ia.resultado_academico = 'Aprobado'
            ), FALSE) AS aprobado,
            COALESCE(BOOL_OR(
                c.estado = TRUE
                AND ia.fecha_retiro IS NULL
                AND ia.resultado_academico
                    IS DISTINCT FROM 'Retirado'
            ), FALSE) AS en_curso,
            COUNT(*) FILTER (
                WHERE ia.resultado_academico = 'Reprobado'
            ) AS reprobaciones
        FROM academia.ramo_malla rm
        JOIN academia.asignatura a
            ON a.id_asignatura = rm.id_asignatura
        LEFT JOIN (
            academia.inscripcion_academica ia
            JOIN academia.curso c
                ON c.id_curso = ia.id_curso
        )
            ON c.id_asignatura = rm.id_asignatura
           AND ia.rut_estudiante = $2
        WHERE rm.id_malla = $1
        GROUP BY rm.id_ramo, a.id_asignatura
        ORDER BY rm.numero_semestre, a.nombre, rm.id_ramo
    )SQL", pqxx::params{contexto.idMalla, rutEstudiante});

    std::map<int, std::size_t> posiciones;

    for (const auto& fila : ramos) {

        RamoSimulado ramo;

        ramo.idRamo = fila[0].as<int>();
        ramo.idAsignatura = fila[1].as<std::string>();
        ramo.nombre = fila[2].as<std::string>();
        ramo.creditos = fila[3].as<int>();
        ramo.numeroSemestre = fila[4].as<int>();
        ramo.tipoRamo = fila[5].as<std::string>();
        ramo.reprobaciones = fila[8].as<int>();

        if (fila[6].as<bool>()) {
            ramo.situacion = SituacionRamo::APROBADO;
        } else if (fila[7].as<bool>()) {
            ramo.situacion = SituacionRamo::EN_CURSO;
        }

        posiciones[ramo.idRamo] = contexto.ramos.size();
        contexto.ramos.push_back(std::move(ramo));
    }

    // ------------------------------------------
    // PRERREQUISITOS DE LA MALLA
    // ------------------------------------------

    const auto requisitos = transaccion.exec(R"SQL(
        SELECT
            p.id_ramo,
            p.id_ramo_requerido
        FROM academia.prerrequisito p
        JOIN academia.ramo_malla rm
            ON rm.id_ramo = p.id_ramo
        WHERE rm.id_malla = $1
        ORDER BY p.id_ramo, p.id_ramo_requerido
    )SQL", pqxx::params{contexto.idMalla});

    for (const auto& fila : requisitos) {

        const auto posicion =
            posiciones.find(fila[0].as<int>());

        if (posicion != posiciones.end()) {

            contexto.ramos[posicion->second]
                .requisitos.push_back(fila[1].as<int>());
        }
    }

    transaccion.commit();

    return contexto;
}


std::optional<OfertaPeriodo>
RepositorioSimulacion::obtenerOfertaSiguiente(
    int idMalla
) const {

    BaseDatos baseDatos;

    auto conexion = baseDatos.conectar();

    pqxx::read_transaction transaccion(conexion);

    const auto periodo = transaccion.exec(R"SQL(
        SELECT
            p.id_periodo,
            p.fecha_inicio::text,
            p.semestre,
            (
                SELECT COUNT(*)::int
                FROM academia.curso c
                WHERE c.id_periodo = p.id_periodo
                  AND c.estado = TRUE
            ) AS cursos
        FROM academia.periodo_academico p
        WHERE p.fecha_inicio > CURRENT_DATE
        ORDER BY p.fecha_inicio, p.semestre, p.id_periodo
        LIMIT 1
    )SQL");

    if (periodo.empty()) {
        return std::nullopt;
    }

    OfertaPeriodo oferta;

    oferta.idPeriodo = periodo[0][0].as<int>();
    oferta.fechaInicio = periodo[0][1].as<std::string>();
    oferta.semestre = periodo[0][2].as<int>();
    oferta.cursosRegistrados = periodo[0][3].as<int>();

    const auto asignaturas = transaccion.exec(R"SQL(
        SELECT DISTINCT c.id_asignatura
        FROM academia.curso c
        JOIN academia.ramo_malla rm
            ON rm.id_asignatura = c.id_asignatura
        WHERE c.id_periodo = $1
          AND c.estado = TRUE
          AND rm.id_malla = $2
    )SQL", pqxx::params{oferta.idPeriodo, idMalla});

    for (const auto& fila : asignaturas) {
        oferta.asignaturas.insert(fila[0].as<std::string>());
    }

    transaccion.commit();

    return oferta;
}
