#include "seguridad_academica/AlcanceCarrera.hpp"
#include "seguridad_academica/PoliticaAlcanceCarrera.hpp"

#include "database/ConexionPostgreSQL.hpp"
#include "dominio/Excepciones.h"
#include "util/ValidadorRut.hpp"

#include <stdexcept>


namespace {

    const std::string ROL_JEFE = "Jefe de Carrera";
    const std::string ROL_DOCENTE = "Docente";

    const std::string MENSAJE_ESTUDIANTE =
        "El estudiante no pertenece a tu carrera.";

}


// ==================================================
// CONSTRUCCION
// ==================================================

AlcanceCarrera::AlcanceCarrera(const Usuario& usuario) {

    administrador_ = usuario.esAdministrador();

    if (administrador_ || !usuario.tieneRol(ROL_JEFE)) {
        return;
    }

    limitado_ = true;

    const std::string rut = usuario.titular()
        ? ValidadorRut::normalizar(usuario.titular()->rut())
        : "";

    if (!rut.empty()) {

        ConexionPostgreSQL db;

        const auto filas = db.ejecutar(
            "SELECT DISTINCT cf.id_carrera "
            "FROM academia.carrera_funcionario cf "
            "WHERE cf.rut_funcionario = $1 "
            "AND LOWER(TRIM(cf.cargo)) = 'jefe de carrera'",
            {rut}
        );

        for (int i = 0; i < PQntuples(filas.get()); ++i) {
            carreras_.insert(PQgetvalue(filas.get(), i, 0));
        }

        // Excepcion 1: cursos que dicta personalmente.
        if (
            usuario.tieneRol(ROL_DOCENTE) &&
            PoliticaAlcanceCarrera::vigente().cursosDictados
        ) {
            docente_ = rut;
        }
    }

    if (carreras_.empty() && !docente_) {

        throw AccesoDenegado(
            "Tu cuenta no tiene una carrera asociada "
            "con el cargo de Jefe de Carrera."
        );
    }
}


void AlcanceCarrera::restringir(
    const std::string& idCarrera
) {

    if (
        idCarrera.empty() ||
        (!limitado_ && !administrador_)
    ) {
        return;
    }

    // El valor forma parte del arreglo enviado a PostgreSQL.
    if (
        idCarrera.size() > 9 ||
        idCarrera.find_first_not_of("0123456789") !=
            std::string::npos
    ) {
        throw std::invalid_argument(
            "El parametro id_carrera no es valido."
        );
    }

    exigirCarrera(idCarrera);

    limitado_ = true;
    carreras_ = {idCarrera};
    docente_.reset();
}


// ==================================================
// CONDICIONES SQL
// ==================================================

std::string AlcanceCarrera::sqlCarreraEstudiante(
    const std::string& rut
) {

    return
        "(SELECT am.id_carrera "
        "FROM academia.estudiante_malla ae "
        "JOIN academia.malla_curricular am "
        "ON am.id_malla = ae.id_malla "
        "WHERE ae.rut_estudiante = " + rut + " "
        "ORDER BY (ae.fecha_termino IS NULL) DESC, "
        "ae.fecha_ingreso DESC, "
        "ae.id_estudiante_malla DESC "
        "LIMIT 1)";
}


std::string AlcanceCarrera::sqlEstudiante(
    const std::string& rut,
    const std::string& carreras
) {

    return "COALESCE(" + sqlCarreraEstudiante(rut) +
        " = ANY(" + carreras + "::int[]), FALSE)";
}


std::string AlcanceCarrera::sqlSinMalla(
    const std::string& rut
) {

    return
        "NOT EXISTS (SELECT 1 "
        "FROM academia.estudiante_malla ae "
        "WHERE ae.rut_estudiante = " + rut + ")";
}


// Excepcion 3: estudiantes sin malla, para asignarles una.
std::string AlcanceCarrera::sqlExcepcionSinMalla(
    const std::string& rut
) {

    return PoliticaAlcanceCarrera::vigente().estudiantesSinMalla
        ? sqlSinMalla(rut)
        : "FALSE";
}


std::string AlcanceCarrera::sqlAsignatura(
    const std::string& idAsignatura,
    const std::string& carreras
) {

    return
        "EXISTS (SELECT 1 "
        "FROM academia.ramo_malla ar "
        "JOIN academia.malla_curricular am "
        "ON am.id_malla = ar.id_malla "
        "WHERE ar.id_asignatura = " + idAsignatura + " "
        "AND am.id_carrera = ANY(" + carreras + "::int[]))";
}


std::string AlcanceCarrera::sqlCurso(
    const std::string& carreras,
    const std::string& docente
) {

    return "(" + sqlAsignatura("c.id_asignatura", carreras) +
        " OR COALESCE(c.rut_funcionario = " + docente +
        "::varchar, FALSE))";
}


std::string AlcanceCarrera::sqlLecturaCurso(
    const std::string& carreras,
    const std::string& docente
) {

    // Excepcion 2: lectura de cursos con alumnos propios.
    if (!PoliticaAlcanceCarrera::vigente().cursosConAlumnosPropios) {
        return sqlCurso(carreras, docente);
    }

    return "(" + sqlCurso(carreras, docente) +
        " OR EXISTS (SELECT 1 "
        "FROM academia.inscripcion_academica ai "
        "WHERE ai.id_curso = c.id_curso AND " +
        sqlEstudiante("ai.rut_estudiante", carreras) + "))";
}


// ==================================================
// PARAMETROS
// ==================================================

std::optional<std::string>
AlcanceCarrera::parametroCarreras() const {

    if (!limitado_) {
        return std::nullopt;
    }

    std::string arreglo = "{";

    for (const auto& id : carreras_) {

        if (arreglo.size() > 1) {
            arreglo += ',';
        }

        arreglo += id;
    }

    return arreglo + "}";
}


std::optional<std::string>
AlcanceCarrera::parametroDocente() const {

    return docente_;
}


std::vector<std::optional<std::string>>
AlcanceCarrera::parametros() const {

    return {parametroCarreras(), docente_};
}


// ==================================================
// CONSULTAS INTERNAS
// ==================================================

void AlcanceCarrera::exigir(
    const std::string& origen,
    const std::string& condicion,
    const std::string& valor,
    const std::string& mensaje
) const {

    if (!limitado_) {
        return;
    }

    auto datos = parametros();
    datos.push_back(valor);

    ConexionPostgreSQL db;

    // Los identificadores se comparan como enteros para que
    // "01" o " 1" no eludan la comprobacion.
    // $2 aparece siempre para que PostgreSQL conozca su tipo.
    const auto filas = db.ejecutar(
        "SELECT 1 FROM " + origen +
        " AND NOT (" + condicion + ")"
        " AND ($1::int[] IS NOT NULL OR $2::varchar IS NULL)"
        " LIMIT 1",
        datos
    );

    if (PQntuples(filas.get()) > 0) {
        throw AccesoDenegado(mensaje);
    }
}


std::set<std::string> AlcanceCarrera::listar(
    const std::string& sql
) const {

    ConexionPostgreSQL db;

    const auto filas = db.ejecutar(sql, parametros());

    std::set<std::string> ids;

    for (int i = 0; i < PQntuples(filas.get()); ++i) {
        ids.insert(PQgetvalue(filas.get(), i, 0));
    }

    return ids;
}


// ==================================================
// CARRERAS, MALLAS Y ASIGNATURAS
// ==================================================

void AlcanceCarrera::exigirCarrera(
    const std::string& idCarrera
) const {

    if (limitado_ && carreras_.count(idCarrera) == 0) {

        throw AccesoDenegado(
            "La carrera indicada no esta a tu cargo."
        );
    }
}


void AlcanceCarrera::exigirMalla(
    const std::string& idMalla
) const {

    exigir(
        "academia.malla_curricular m "
        "WHERE m.id_malla = $3::int",
        "m.id_carrera = ANY($1::int[])",
        idMalla,
        "La malla curricular no pertenece a tu carrera."
    );
}


void AlcanceCarrera::exigirTrayectoria(
    const std::string& idEstudianteMalla
) const {

    exigir(
        "academia.estudiante_malla t "
        "JOIN academia.malla_curricular m "
        "ON m.id_malla = t.id_malla "
        "WHERE t.id_estudiante_malla = $3::int",
        "m.id_carrera = ANY($1::int[])",
        idEstudianteMalla,
        "La trayectoria no pertenece a tu carrera."
    );
}


void AlcanceCarrera::exigirAsignatura(
    const std::string& idAsignatura
) const {

    exigir(
        "academia.asignatura a "
        "WHERE a.id_asignatura = BTRIM($3, E' \\t\\r\\n')",
        sqlAsignatura("a.id_asignatura", "$1"),
        idAsignatura,
        "La asignatura no esta en ninguna malla de tu carrera."
    );
}


// ==================================================
// ESTUDIANTES
// ==================================================

void AlcanceCarrera::exigirEstudiante(
    const std::string& rut
) const {

    exigir(
        "academia.estudiante e WHERE e.rut = $3",
        sqlEstudiante("e.rut", "$1"),
        ValidadorRut::normalizar(rut),
        MENSAJE_ESTUDIANTE
    );
}


void AlcanceCarrera::exigirEstudianteOSinMalla(
    const std::string& rut
) const {

    exigir(
        "academia.estudiante e WHERE e.rut = $3",
        sqlEstudiante("e.rut", "$1") +
        " OR " + sqlExcepcionSinMalla("e.rut"),
        ValidadorRut::normalizar(rut),
        MENSAJE_ESTUDIANTE
    );
}


// ==================================================
// CURSOS, EVALUACIONES E INSCRIPCIONES
// ==================================================

void AlcanceCarrera::exigirCurso(
    const std::string& idCurso
) const {

    exigir(
        "academia.curso c WHERE c.id_curso = $3::int",
        sqlCurso("$1", "$2"),
        idCurso,
        "El curso no pertenece a tu carrera."
    );
}


void AlcanceCarrera::exigirLecturaCurso(
    const std::string& idCurso
) const {

    exigir(
        "academia.curso c WHERE c.id_curso = $3::int",
        sqlLecturaCurso("$1", "$2"),
        idCurso,
        "El curso no pertenece a tu carrera."
    );
}


void AlcanceCarrera::exigirEvaluacion(
    const std::string& idEvaluacion
) const {

    exigir(
        "academia.evaluacion ev "
        "JOIN academia.curso c ON c.id_curso = ev.id_curso "
        "WHERE ev.id_evaluacion = $3::int",
        sqlCurso("$1", "$2"),
        idEvaluacion,
        "La evaluacion no pertenece a tu carrera."
    );
}


void AlcanceCarrera::exigirInscripcion(
    const std::string& idInscripcion
) const {

    exigir(
        "academia.inscripcion_academica i "
        "JOIN academia.curso c ON c.id_curso = i.id_curso "
        "WHERE i.id_inscripcion = $3::int",
        sqlEstudiante("i.rut_estudiante", "$1") +
        " OR COALESCE(c.rut_funcionario = $2::varchar, FALSE)",
        idInscripcion,
        MENSAJE_ESTUDIANTE
    );
}


// ==================================================
// FILTRO DE LISTAS
// ==================================================

std::set<std::string> AlcanceCarrera::cursosVisibles() const {

    return listar(
        "SELECT c.id_curso FROM academia.curso c WHERE " +
        sqlLecturaCurso("$1", "$2")
    );
}


std::set<std::string>
AlcanceCarrera::inscripcionesVisibles() const {

    return listar(
        "SELECT i.id_inscripcion "
        "FROM academia.inscripcion_academica i "
        "JOIN academia.curso c ON c.id_curso = i.id_curso "
        "WHERE " + sqlEstudiante("i.rut_estudiante", "$1") +
        " OR COALESCE(c.rut_funcionario = $2::varchar, FALSE)"
    );
}
