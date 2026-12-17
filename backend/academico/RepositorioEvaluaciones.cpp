#include "RepositorioEvaluaciones.hpp"
#include "../database/ConexionPostgreSQL.hpp"

#include <string>
#include <vector>
#include <optional>


namespace {

    // ==============================================
    // FUNCIONES AUXILIARES
    // ==============================================

    std::string campo(
        PGresult* resultado,
        int fila,
        int columna
    ) {
        return PQgetisnull(resultado, fila, columna)
            ? ""
            : PQgetvalue(resultado, fila, columna);
    }


    std::optional<std::string> campoOpcional(
        PGresult* resultado,
        int fila,
        int columna
    ) {
        if (PQgetisnull(resultado, fila, columna)) {
            return std::nullopt;
        }

        return std::string(
            PQgetvalue(resultado, fila, columna)
        );
    }


    std::optional<int> campoEnteroOpcional(
        PGresult* resultado,
        int fila,
        int columna
    ) {
        if (PQgetisnull(resultado, fila, columna)) {
            return std::nullopt;
        }

        return std::stoi(
            campo(resultado, fila, columna)
        );
    }


    bool campoBooleano(
        PGresult* resultado,
        int fila,
        int columna
    ) {
        return campo(resultado, fila, columna) == "t";
    }


    std::string booleanoSQL(bool valor) {

        return valor ? "true" : "false";
    }


    std::optional<std::string> filtroOpcional(
        const std::string& valor
    ) {
        if (valor.empty()) {
            return std::nullopt;
        }

        return valor;
    }


    std::optional<std::string> enteroOpcionalSQL(
        const std::optional<int>& valor
    ) {
        if (!valor.has_value()) {
            return std::nullopt;
        }

        return std::to_string(valor.value());
    }


    // ==============================================
    // CONVERSION DE EVALUACIONES
    // ==============================================

    EvaluacionAcademica convertirEvaluacion(
        PGresult* resultado,
        int fila
    ) {
        EvaluacionAcademica evaluacion;

        evaluacion.idEvaluacion =
            campo(resultado, fila, 0);

        evaluacion.nombre =
            campo(resultado, fila, 1);

        evaluacion.tipoEvaluacion =
            campo(resultado, fila, 2);

        evaluacion.fechaInicio =
            campo(resultado, fila, 3);

        evaluacion.fechaFin =
            campo(resultado, fila, 4);

        evaluacion.ponderacion =
            campo(resultado, fila, 5);

        evaluacion.idCurso =
            campo(resultado, fila, 6);

        evaluacion.idAsignatura =
            campo(resultado, fila, 7);

        evaluacion.nombreAsignatura =
            campo(resultado, fila, 8);

        return evaluacion;
    }


    // ==============================================
    // CONVERSION DE RESULTADOS
    // ==============================================

    ResultadoEvaluacion convertirResultado(
        PGresult* resultado,
        int fila
    ) {
        ResultadoEvaluacion datos;

        datos.idInscripcion =
            campo(resultado, fila, 0);

        datos.idEvaluacion =
            campo(resultado, fila, 1);

        datos.diaEntrega =
            campoEnteroOpcional(resultado, fila, 2);

        datos.calificacion =
            campoOpcional(resultado, fila, 3);

        datos.calificacionTransferida =
            campoBooleano(resultado, fila, 4);

        datos.rutEstudiante =
            campo(resultado, fila, 5);

        datos.nombreEstudiante =
            campo(resultado, fila, 6);

        datos.nombreEvaluacion =
            campo(resultado, fila, 7);

        datos.ponderacion =
            campo(resultado, fila, 8);

        datos.idCurso =
            campo(resultado, fila, 9);

        return datos;
    }


    // ==============================================
    // CONSULTAS BASE
    // ==============================================

    const std::string consultaEvaluaciones =

        "SELECT "
        "    ev.id_evaluacion::text, "
        "    ev.nombre, "
        "    ev.tipo_evaluacion, "
        "    ev.fecha_inicio::text, "
        "    ev.fecha_fin::text, "
        "    ev.ponderacion::text, "
        "    c.id_curso::text, "
        "    a.id_asignatura, "
        "    a.nombre "

        "FROM academia.evaluacion ev "

        "JOIN academia.curso c "
        "    ON c.id_curso = ev.id_curso "

        "JOIN academia.asignatura a "
        "    ON a.id_asignatura = c.id_asignatura ";


    const std::string consultaResultados =

        "SELECT "
        "    re.id_inscripcion::text, "
        "    re.id_evaluacion::text, "
        "    re.dia_entrega, "
        "    re.calificacion::text, "
        "    re.calificacion_transferida, "
        "    e.rut, "

        "    CONCAT_WS(' ', "
        "        e.nombres, "
        "        e.apellido_paterno, "
        "        e.apellido_materno"
        "    ), "

        "    ev.nombre, "
        "    ev.ponderacion::text, "
        "    i.id_curso::text "

        "FROM academia.resultado_evaluacion re "

        "JOIN academia.inscripcion_academica i "
        "    ON i.id_inscripcion = re.id_inscripcion "

        "JOIN academia.evaluacion ev "
        "    ON ev.id_evaluacion = re.id_evaluacion "
        "    AND ev.id_curso = i.id_curso "

        "JOIN academia.estudiante e "
        "    ON e.rut = i.rut_estudiante ";

}


// ==================================================
// EVALUACIONES
// ==================================================


std::vector<EvaluacionAcademica>
RepositorioEvaluaciones::evaluaciones(
    const std::string& idCurso
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaEvaluaciones +

        "WHERE ev.id_curso = $1::integer "

        "ORDER BY "
        "    ev.fecha_inicio, "
        "    ev.fecha_fin, "
        "    ev.id_evaluacion",

        {idCurso}
    );

    std::vector<EvaluacionAcademica> evaluaciones;

    for (
        int fila = 0;
        fila < PQntuples(resultado.get());
        ++fila
    ) {
        evaluaciones.push_back(
            convertirEvaluacion(
                resultado.get(),
                fila
            )
        );
    }

    return evaluaciones;
}


std::optional<EvaluacionAcademica>
RepositorioEvaluaciones::obtenerEvaluacion(
    const std::string& idEvaluacion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaEvaluaciones +

        "WHERE ev.id_evaluacion = $1::integer",

        {idEvaluacion}
    );

    if (PQntuples(resultado.get()) == 0) {
        return std::nullopt;
    }

    return convertirEvaluacion(
        resultado.get(),
        0
    );
}


bool RepositorioEvaluaciones::crearEvaluacion(
    const EvaluacionAcademica& evaluacion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "INSERT INTO academia.evaluacion ("
        "    nombre, "
        "    tipo_evaluacion, "
        "    fecha_inicio, "
        "    fecha_fin, "
        "    ponderacion, "
        "    id_curso"
        ") "

        "SELECT "
        "    $1, "
        "    $2, "
        "    $3::date, "
        "    $4::date, "
        "    $5::numeric, "
        "    c.id_curso "

        "FROM academia.curso c "

        "JOIN academia.periodo_academico p "
        "    ON p.id_periodo = c.id_periodo "

        "WHERE c.id_curso = $6::integer "
        "AND c.estado = TRUE "

        "AND $3::date >= p.fecha_inicio "
        "AND $4::date >= $3::date "

        "AND $5::numeric BETWEEN 0 AND 100 "

        "RETURNING id_evaluacion",

        {
            evaluacion.nombre,
            evaluacion.tipoEvaluacion,
            evaluacion.fechaInicio,
            evaluacion.fechaFin,
            evaluacion.ponderacion,
            evaluacion.idCurso
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioEvaluaciones::editarEvaluacion(
    const EvaluacionAcademica& evaluacion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "UPDATE academia.evaluacion ev "

        "SET "
        "    nombre = $2, "
        "    tipo_evaluacion = $3, "
        "    fecha_inicio = $4::date, "
        "    fecha_fin = $5::date, "
        "    ponderacion = $6::numeric "

        "FROM academia.curso c "

        "JOIN academia.periodo_academico p "
        "    ON p.id_periodo = c.id_periodo "

        "WHERE ev.id_evaluacion = $1::integer "
        "AND ev.id_curso = c.id_curso "
        "AND c.id_curso = $7::integer "
        "AND c.estado = TRUE "

        "AND $4::date >= p.fecha_inicio "
        "AND $5::date >= $4::date "

        "AND $6::numeric BETWEEN 0 AND 100 "

        "RETURNING ev.id_evaluacion",

        {
            evaluacion.idEvaluacion,
            evaluacion.nombre,
            evaluacion.tipoEvaluacion,
            evaluacion.fechaInicio,
            evaluacion.fechaFin,
            evaluacion.ponderacion,
            evaluacion.idCurso
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioEvaluaciones::eliminarEvaluacion(
    const std::string& idEvaluacion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "DELETE FROM academia.evaluacion ev "

        "USING academia.curso c "

        "WHERE ev.id_evaluacion = $1::integer "
        "AND c.id_curso = ev.id_curso "
        "AND c.estado = TRUE "

        "AND NOT EXISTS ("

        "    SELECT 1 "

        "    FROM academia.resultado_evaluacion re "

        "    WHERE re.id_evaluacion = "
        "          ev.id_evaluacion"

        ") "

        "RETURNING ev.id_evaluacion",

        {idEvaluacion}
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// RESULTADOS DE EVALUACION
// ==================================================


std::vector<ResultadoEvaluacion>
RepositorioEvaluaciones::resultados(
    const std::string& idCurso,
    const std::string& idEvaluacion,
    const std::string& idInscripcion,
    const std::string& rutEstudiante
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaResultados +

        "WHERE "

        "($1::integer IS NULL "
        " OR i.id_curso = $1::integer) "

        "AND "

        "($2::integer IS NULL "
        " OR re.id_evaluacion = $2::integer) "

        "AND "

        "($3::integer IS NULL "
        " OR re.id_inscripcion = $3::integer) "

        "AND "

        "($4::varchar IS NULL "
        " OR i.rut_estudiante = $4::varchar) "

        "ORDER BY "
        "    e.apellido_paterno, "
        "    e.apellido_materno, "
        "    e.nombres, "
        "    ev.fecha_inicio, "
        "    re.id_evaluacion, "
        "    re.id_inscripcion",

        {
            filtroOpcional(idCurso),
            filtroOpcional(idEvaluacion),
            filtroOpcional(idInscripcion),
            filtroOpcional(rutEstudiante)
        }
    );

    std::vector<ResultadoEvaluacion> resultados;

    for (
        int fila = 0;
        fila < PQntuples(resultado.get());
        ++fila
    ) {
        resultados.push_back(
            convertirResultado(
                resultado.get(),
                fila
            )
        );
    }

    return resultados;
}


std::optional<ResultadoEvaluacion>
RepositorioEvaluaciones::obtenerResultado(
    const std::string& idInscripcion,
    const std::string& idEvaluacion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaResultados +

        "WHERE re.id_inscripcion = $1::integer "
        "AND re.id_evaluacion = $2::integer",

        {
            idInscripcion,
            idEvaluacion
        }
    );

    if (PQntuples(resultado.get()) == 0) {
        return std::nullopt;
    }

    return convertirResultado(
        resultado.get(),
        0
    );
}


bool RepositorioEvaluaciones::registrarResultado(
    const ResultadoEvaluacion& resultado
) const {

    ConexionPostgreSQL db;

    auto consulta = db.ejecutar(

        "INSERT INTO academia.resultado_evaluacion ("
        "    id_inscripcion, "
        "    id_evaluacion, "
        "    dia_entrega, "
        "    calificacion, "
        "    calificacion_transferida"
        ") "

        "SELECT "
        "    i.id_inscripcion, "
        "    ev.id_evaluacion, "
        "    $3::smallint, "
        "    $4::numeric, "
        "    $5::boolean "

        "FROM academia.inscripcion_academica i "

        "JOIN academia.evaluacion ev "
        "    ON ev.id_curso = i.id_curso "

        "JOIN academia.curso c "
        "    ON c.id_curso = i.id_curso "

        "WHERE i.id_inscripcion = $1::integer "
        "AND ev.id_evaluacion = $2::integer "

        "AND c.estado = TRUE "
        "AND i.resultado_academico IS NULL "
        "AND i.fecha_retiro IS NULL "

        "AND ("
        "    $3::smallint IS NULL "
        "    OR $3::smallint >= 0"
        ") "

        "AND ("
        "    $4::numeric IS NULL "
        "    OR $4::numeric BETWEEN 1 AND 7"
        ") "

        "AND ("
        "    $5::boolean = FALSE "
        "    OR $4::numeric IS NOT NULL"
        ") "

        "ON CONFLICT ("
        "    id_inscripcion, "
        "    id_evaluacion"
        ") DO NOTHING "

        "RETURNING id_inscripcion",

        {
            resultado.idInscripcion,

            resultado.idEvaluacion,

            enteroOpcionalSQL(
                resultado.diaEntrega
            ),

            resultado.calificacion,

            booleanoSQL(
                resultado.calificacionTransferida
            )
        }
    );

    return PQntuples(consulta.get()) == 1;
}


bool RepositorioEvaluaciones::editarResultado(
    const ResultadoEvaluacion& resultado
) const {

    ConexionPostgreSQL db;

    auto consulta = db.ejecutar(

        "UPDATE academia.resultado_evaluacion re "

        "SET "
        "    dia_entrega = $3::smallint, "
        "    calificacion = $4::numeric, "
        "    calificacion_transferida = $5::boolean "

        "FROM academia.inscripcion_academica i "

        "JOIN academia.curso c "
        "    ON c.id_curso = i.id_curso "

        "JOIN academia.evaluacion ev "
        "    ON ev.id_curso = i.id_curso "

        "WHERE re.id_inscripcion = $1::integer "
        "AND re.id_evaluacion = $2::integer "

        "AND i.id_inscripcion = re.id_inscripcion "
        "AND ev.id_evaluacion = re.id_evaluacion "

        "AND c.estado = TRUE "
        "AND i.resultado_academico IS NULL "
        "AND i.fecha_retiro IS NULL "

        "AND ("
        "    $3::smallint IS NULL "
        "    OR $3::smallint >= 0"
        ") "

        "AND ("
        "    $4::numeric IS NULL "
        "    OR $4::numeric BETWEEN 1 AND 7"
        ") "

        "AND ("
        "    $5::boolean = FALSE "
        "    OR $4::numeric IS NOT NULL"
        ") "

        "RETURNING re.id_inscripcion",

        {
            resultado.idInscripcion,

            resultado.idEvaluacion,

            enteroOpcionalSQL(
                resultado.diaEntrega
            ),

            resultado.calificacion,

            booleanoSQL(
                resultado.calificacionTransferida
            )
        }
    );

    return PQntuples(consulta.get()) == 1;
}


bool RepositorioEvaluaciones::eliminarResultado(
    const std::string& idInscripcion,
    const std::string& idEvaluacion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "DELETE FROM academia.resultado_evaluacion re "

        "USING academia.inscripcion_academica i, "
        "      academia.evaluacion ev, "
        "      academia.curso c "

        "WHERE re.id_inscripcion = $1::integer "
        "AND re.id_evaluacion = $2::integer "

        "AND i.id_inscripcion = re.id_inscripcion "
        "AND ev.id_evaluacion = re.id_evaluacion "

        "AND c.id_curso = i.id_curso "
        "AND ev.id_curso = c.id_curso "

        "AND c.estado = TRUE "
        "AND i.resultado_academico IS NULL "
        "AND i.fecha_retiro IS NULL "

        "RETURNING re.id_inscripcion",

        {
            idInscripcion,
            idEvaluacion
        }
    );

    return PQntuples(resultado.get()) == 1;
}