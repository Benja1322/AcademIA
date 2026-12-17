
#include "RepositorioOperativo.hpp"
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


    int campoEntero(
        PGresult* resultado,
        int fila,
        int columna
    ) {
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


    std::optional<std::string> filtroOpcional(
        const std::string& valor
    ) {
        if (valor.empty()) {
            return std::nullopt;
        }

        return valor;
    }


    // ==============================================
    // CONVERSION DE PERIODOS
    // ==============================================

    PeriodoAcademico convertirPeriodo(
        PGresult* resultado,
        int fila
    ) {

        PeriodoAcademico periodo;

        periodo.idPeriodo =
            campo(resultado, fila, 0);

        periodo.fechaInicio =
            campo(resultado, fila, 1);

        periodo.semestre =
            campoEntero(resultado, fila, 2);

        return periodo;
    }


    // ==============================================
    // CONVERSION DE DOCENTES
    // ==============================================

    DocenteDisponible convertirDocente(
        PGresult* resultado,
        int fila
    ) {

        DocenteDisponible docente;

        docente.rut =
            campo(resultado, fila, 0);

        docente.nombreDocente =
            campo(resultado, fila, 1);

        return docente;
    }


    // ==============================================
    // CONVERSION DE CURSOS
    // ==============================================

    CursoAcademico convertirCurso(
        PGresult* resultado,
        int fila
    ) {

        CursoAcademico curso;

        curso.idCurso =
            campo(resultado, fila, 0);

        curso.paralelo =
            campoEntero(resultado, fila, 1);

        curso.estado =
            campoBooleano(resultado, fila, 2);

        curso.idAsignatura =
            campo(resultado, fila, 3);

        curso.nombreAsignatura =
            campo(resultado, fila, 4);

        curso.idPeriodo =
            campo(resultado, fila, 5);

        curso.fechaInicioPeriodo =
            campo(resultado, fila, 6);

        curso.semestrePeriodo =
            campoEntero(resultado, fila, 7);

        curso.rutFuncionario =
            campo(resultado, fila, 8);

        curso.nombreDocente =
            campo(resultado, fila, 9);

        return curso;
    }


    // ==============================================
    // CONVERSION DE INSCRIPCIONES
    // ==============================================

    InscripcionAcademica convertirInscripcion(
        PGresult* resultado,
        int fila
    ) {

        InscripcionAcademica inscripcion;

        inscripcion.idInscripcion =
            campo(resultado, fila, 0);

        inscripcion.creditosCursados =
            campoEntero(resultado, fila, 1);

        inscripcion.intentosPrevios =
            campoEntero(resultado, fila, 2);

        inscripcion.resultadoAcademico =
            campoOpcional(resultado, fila, 3);

        inscripcion.fechaInscripcion =
            campo(resultado, fila, 4);

        inscripcion.fechaRetiro =
            campoOpcional(resultado, fila, 5);

        inscripcion.idCurso =
            campo(resultado, fila, 6);

        inscripcion.rutEstudiante =
            campo(resultado, fila, 7);

        inscripcion.nombreEstudiante =
            campo(resultado, fila, 8);

        inscripcion.idAsignatura =
            campo(resultado, fila, 9);

        inscripcion.nombreAsignatura =
            campo(resultado, fila, 10);

        return inscripcion;
    }


    // ==============================================
    // CONSULTAS BASE
    // ==============================================

    const std::string consultaPeriodos =

        "SELECT "
        "p.id_periodo::text, "
        "p.fecha_inicio::text, "
        "p.semestre "
        "FROM academia.periodo_academico p ";


    const std::string consultaDocentes =

        "SELECT DISTINCT "
        "f.rut, "
        "CONCAT_WS(' ', "
        "    f.nombres, "
        "    f.apellido_paterno, "
        "    f.apellido_materno"
        ") AS nombre_docente "

        "FROM academia.funcionario f "

        "JOIN academia.carrera_funcionario cf "
        "    ON cf.rut_funcionario = f.rut "

        "JOIN academia.carrera c "
        "    ON c.id_carrera = cf.id_carrera "

        "WHERE f.estado = TRUE "
        "AND c.estado = TRUE "
        "AND LOWER(TRIM(cf.cargo)) = 'docente' "

        "ORDER BY nombre_docente, f.rut";


    const std::string consultaCursos =

        "SELECT "
        "c.id_curso::text, "
        "c.paralelo, "
        "c.estado, "
        "a.id_asignatura, "
        "a.nombre, "
        "p.id_periodo::text, "
        "p.fecha_inicio::text, "
        "p.semestre, "
        "f.rut, "
        "CONCAT_WS(' ', "
        "    f.nombres, "
        "    f.apellido_paterno, "
        "    f.apellido_materno"
        ") "
        "FROM academia.curso c "
        "JOIN academia.asignatura a "
        "    ON a.id_asignatura = c.id_asignatura "
        "JOIN academia.periodo_academico p "
        "    ON p.id_periodo = c.id_periodo "
        "JOIN academia.funcionario f "
        "    ON f.rut = c.rut_funcionario ";


    const std::string consultaInscripciones =

        "SELECT "
        "i.id_inscripcion::text, "
        "i.creditos_cursados, "
        "i.intentos_previos, "
        "i.resultado_academico, "
        "i.fecha_inscripcion::text, "
        "i.fecha_retiro::text, "
        "i.id_curso::text, "
        "e.rut, "
        "CONCAT_WS(' ', "
        "    e.nombres, "
        "    e.apellido_paterno, "
        "    e.apellido_materno"
        "), "
        "a.id_asignatura, "
        "a.nombre "
        "FROM academia.inscripcion_academica i "
        "JOIN academia.estudiante e "
        "    ON e.rut = i.rut_estudiante "
        "JOIN academia.curso c "
        "    ON c.id_curso = i.id_curso "
        "JOIN academia.asignatura a "
        "    ON a.id_asignatura = c.id_asignatura ";

}


// ==================================================
// PERIODOS ACADEMICOS
// ==================================================


std::vector<PeriodoAcademico>
RepositorioOperativo::periodos() const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaPeriodos +

        "ORDER BY "
        "p.fecha_inicio DESC, "
        "p.semestre DESC, "
        "p.id_periodo DESC"
    );

    std::vector<PeriodoAcademico> periodos;

    for (
        int fila = 0;
        fila < PQntuples(resultado.get());
        ++fila
    ) {
        periodos.push_back(
            convertirPeriodo(resultado.get(), fila)
        );
    }

    return periodos;
}


std::optional<PeriodoAcademico>
RepositorioOperativo::obtenerPeriodo(
    const std::string& idPeriodo
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaPeriodos +

        "WHERE p.id_periodo = $1::integer",

        {idPeriodo}
    );

    if (PQntuples(resultado.get()) == 0) {
        return std::nullopt;
    }

    return convertirPeriodo(resultado.get(), 0);
}


bool RepositorioOperativo::crearPeriodo(
    const PeriodoAcademico& periodo
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "INSERT INTO academia.periodo_academico ("
        "    fecha_inicio, "
        "    semestre"
        ") VALUES ("
        "    $1::date, "
        "    $2::smallint"
        ") "
        "RETURNING id_periodo",

        {
            periodo.fechaInicio,
            std::to_string(periodo.semestre)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioOperativo::editarPeriodo(
    const PeriodoAcademico& periodo
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "UPDATE academia.periodo_academico p "
        "SET "
        "    fecha_inicio = $2::date, "
        "    semestre = $3::smallint "
        "WHERE p.id_periodo = $1::integer "
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.curso c "
        "    WHERE c.id_periodo = p.id_periodo"
        ") "
        "RETURNING p.id_periodo",

        {
            periodo.idPeriodo,
            periodo.fechaInicio,
            std::to_string(periodo.semestre)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// DOCENTES DISPONIBLES
// ==================================================


std::vector<DocenteDisponible>
RepositorioOperativo::docentes() const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        consultaDocentes
    );

    std::vector<DocenteDisponible> docentes;

    docentes.reserve(
        PQntuples(resultado.get())
    );

    for (
        int fila = 0;
        fila < PQntuples(resultado.get());
        ++fila
    ) {

        docentes.push_back(
            convertirDocente(
                resultado.get(),
                fila
            )
        );
    }

    return docentes;
}


// ==================================================
// CURSOS
// ==================================================


std::vector<CursoAcademico>
RepositorioOperativo::cursos(
    const std::string& idPeriodo,
    const std::string& idAsignatura,
    const std::string& rutFuncionario
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaCursos +

        "WHERE "
        "($1::integer IS NULL "
        " OR c.id_periodo = $1::integer) "

        "AND "
        "($2::varchar IS NULL "
        " OR c.id_asignatura = $2::varchar) "

        "AND "
        "($3::varchar IS NULL "
        " OR c.rut_funcionario = $3::varchar) "

        "ORDER BY "
        "p.fecha_inicio DESC, "
        "a.nombre, "
        "c.paralelo, "
        "c.id_curso",

        {
            filtroOpcional(idPeriodo),
            filtroOpcional(idAsignatura),
            filtroOpcional(rutFuncionario)
        }
    );

    std::vector<CursoAcademico> cursos;

    for (
        int fila = 0;
        fila < PQntuples(resultado.get());
        ++fila
    ) {
        cursos.push_back(
            convertirCurso(resultado.get(), fila)
        );
    }

    return cursos;
}


std::optional<CursoAcademico>
RepositorioOperativo::obtenerCurso(
    const std::string& idCurso
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaCursos +

        "WHERE c.id_curso = $1::integer",

        {idCurso}
    );

    if (PQntuples(resultado.get()) == 0) {
        return std::nullopt;
    }

    return convertirCurso(resultado.get(), 0);
}


bool RepositorioOperativo::crearCurso(
    const CursoAcademico& curso
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "INSERT INTO academia.curso ("
        "    paralelo, "
        "    estado, "
        "    id_asignatura, "
        "    id_periodo, "
        "    rut_funcionario"
        ") "

        "SELECT "
        "    $1::smallint, "
        "    TRUE, "
        "    a.id_asignatura, "
        "    p.id_periodo, "
        "    f.rut "

        "FROM academia.asignatura a "

        "CROSS JOIN academia.periodo_academico p "

        "CROSS JOIN academia.funcionario f "

        "WHERE a.id_asignatura = $2 "
        "AND p.id_periodo = $3::integer "
        "AND f.rut = $4 "
        "AND f.estado = TRUE "
        "AND $1::smallint > 0 "

        "RETURNING id_curso",

        {
            std::to_string(curso.paralelo),
            curso.idAsignatura,
            curso.idPeriodo,
            curso.rutFuncionario
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioOperativo::editarCurso(
    const CursoAcademico& curso
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "UPDATE academia.curso c "

        "SET "
        "    paralelo = $2::smallint, "
        "    id_asignatura = $3, "
        "    id_periodo = $4::integer, "
        "    rut_funcionario = $5 "

        "WHERE c.id_curso = $1::integer "
        "AND c.estado = TRUE "
        "AND $2::smallint > 0 "

        "AND EXISTS ("
        "    SELECT 1 "
        "    FROM academia.funcionario f "
        "    WHERE f.rut = $5 "
        "    AND f.estado = TRUE"
        ") "

        "RETURNING c.id_curso",

        {
            curso.idCurso,
            std::to_string(curso.paralelo),
            curso.idAsignatura,
            curso.idPeriodo,
            curso.rutFuncionario
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioOperativo::cerrarCurso(
    const std::string& idCurso
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "UPDATE academia.curso "
        "SET estado = FALSE "
        "WHERE id_curso = $1::integer "
        "AND estado = TRUE "
        "RETURNING id_curso",

        {idCurso}
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// INSCRIPCIONES ACADEMICAS
// ==================================================


std::vector<InscripcionAcademica>
RepositorioOperativo::inscripciones(
    const std::string& idCurso,
    const std::string& rutEstudiante
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaInscripciones +

        "WHERE "
        "($1::integer IS NULL "
        " OR i.id_curso = $1::integer) "

        "AND "
        "($2::varchar IS NULL "
        " OR i.rut_estudiante = $2::varchar) "

        "ORDER BY "
        "i.fecha_inscripcion DESC, "
        "e.apellido_paterno, "
        "e.apellido_materno, "
        "e.nombres, "
        "i.id_inscripcion",

        {
            filtroOpcional(idCurso),
            filtroOpcional(rutEstudiante)
        }
    );

    std::vector<InscripcionAcademica> inscripciones;

    for (
        int fila = 0;
        fila < PQntuples(resultado.get());
        ++fila
    ) {
        inscripciones.push_back(
            convertirInscripcion(
                resultado.get(),
                fila
            )
        );
    }

    return inscripciones;
}


std::optional<InscripcionAcademica>
RepositorioOperativo::obtenerInscripcion(
    const std::string& idInscripcion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        consultaInscripciones +

        "WHERE i.id_inscripcion = $1::integer",

        {idInscripcion}
    );

    if (PQntuples(resultado.get()) == 0) {
        return std::nullopt;
    }

    return convertirInscripcion(
        resultado.get(),
        0
    );
}


bool RepositorioOperativo::crearInscripcion(
    const InscripcionAcademica& inscripcion
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "INSERT INTO academia.inscripcion_academica ("
        "    creditos_cursados, "
        "    intentos_previos, "
        "    resultado_academico, "
        "    fecha_inscripcion, "
        "    fecha_retiro, "
        "    id_curso, "
        "    rut_estudiante"
        ") "

        "SELECT "
        "    $1::smallint, "
        "    $2::smallint, "
        "    NULL, "
        "    $3::date, "
        "    NULL, "
        "    c.id_curso, "
        "    e.rut "

        "FROM academia.curso c "

        "CROSS JOIN academia.estudiante e "

        "WHERE c.id_curso = $4::integer "
        "AND e.rut = $5 "
        "AND c.estado = TRUE "
        "AND e.estado = TRUE "
        "AND $1::smallint > 0 "
        "AND $2::smallint >= 0 "

        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.inscripcion_academica i "
        "    WHERE i.id_curso = c.id_curso "
        "    AND i.rut_estudiante = e.rut"
        ") "

        "RETURNING id_inscripcion",

        {
            std::to_string(
                inscripcion.creditosCursados
            ),

            std::to_string(
                inscripcion.intentosPrevios
            ),

            inscripcion.fechaInscripcion,

            inscripcion.idCurso,

            inscripcion.rutEstudiante
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioOperativo::retirarInscripcion(
    const std::string& idInscripcion,
    const std::string& fechaRetiro
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "UPDATE academia.inscripcion_academica i "

        "SET "
        "    resultado_academico = 'Retirado', "
        "    fecha_retiro = $2::date "

        "FROM academia.curso c "

        "WHERE i.id_inscripcion = $1::integer "
        "AND c.id_curso = i.id_curso "
        "AND c.estado = TRUE "
        "AND i.resultado_academico IS NULL "
        "AND i.fecha_retiro IS NULL "
        "AND $2::date >= i.fecha_inscripcion "

        "RETURNING i.id_inscripcion",

        {
            idInscripcion,
            fechaRetiro
        }
    );

    return PQntuples(resultado.get()) == 1;
}
