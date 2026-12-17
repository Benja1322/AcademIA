#include "RepositorioAcademico.hpp"
#include "../database/ConexionPostgreSQL.hpp"

#include <string>
#include <vector>
#include <optional>
#include <stdexcept>

namespace {

    std::string campo(
        PGresult* resultado,
        int fila,
        int columna
    ) {

        if (PQgetisnull(resultado, fila, columna)) {
            return "";
        }

        return PQgetvalue(resultado, fila, columna);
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


    std::string booleanoSQL(bool valor) {

        return valor ? "true" : "false";
    }


    // Convertir una fila SQL en una asignatura.
    Asignatura convertirAsignatura(
        PGresult* resultado,
        int fila
    ) {

        Asignatura asignatura;

        asignatura.idAsignatura =
            campo(resultado, fila, 0);

        asignatura.nombre =
            campo(resultado, fila, 1);

        asignatura.creditos =
            campoEntero(resultado, fila, 2);

        return asignatura;
    }


    // Convertir una fila SQL en una malla curricular.
    MallaCurricular convertirMalla(
        PGresult* resultado,
        int fila
    ) {

        MallaCurricular malla;

        malla.idMalla =
            campo(resultado, fila, 0);

        malla.idCarrera =
            campo(resultado, fila, 1);

        malla.nombreCarrera =
            campo(resultado, fila, 2);

        malla.nombre =
            campo(resultado, fila, 3);

        malla.anioVigencia =
            campoEntero(resultado, fila, 4);

        malla.cantidadSemestres =
            campoEntero(resultado, fila, 5);

        malla.estado =
            campoBooleano(resultado, fila, 6);

        return malla;
    }


    // Convertir una fila SQL en una trayectoria.
    EstudianteMalla convertirTrayectoria(
        PGresult* resultado,
        int fila
    ) {

        EstudianteMalla trayectoria;

        trayectoria.idEstudianteMalla =
            campo(resultado, fila, 0);

        trayectoria.rutEstudiante =
            campo(resultado, fila, 1);

        trayectoria.idMalla =
            campo(resultado, fila, 2);

        trayectoria.nombreMalla =
            campo(resultado, fila, 3);

        trayectoria.idCarrera =
            campo(resultado, fila, 4);

        trayectoria.nombreCarrera =
            campo(resultado, fila, 5);

        trayectoria.fechaIngreso =
            campo(resultado, fila, 6);

        trayectoria.fechaTermino =
            campoOpcional(resultado, fila, 7);

        trayectoria.estado =
            campo(resultado, fila, 8);

        return trayectoria;
    }


    const std::string consultaMallas =

        "SELECT "
        "m.id_malla::text, "
        "c.id_carrera::text, "
        "c.nombre, "
        "m.nombre, "
        "m.anio_vigencia, "
        "m.cantidad_semestres, "
        "m.estado "

        "FROM academia.malla_curricular m "

        "JOIN academia.carrera c "
        "ON c.id_carrera = m.id_carrera ";


    const std::string consultaTrayectorias =

        "SELECT "
        "em.id_estudiante_malla::text, "
        "em.rut_estudiante, "
        "m.id_malla::text, "
        "m.nombre, "
        "c.id_carrera::text, "
        "c.nombre, "
        "em.fecha_ingreso::text, "
        "em.fecha_termino::text, "
        "em.estado "

        "FROM academia.estudiante_malla em "

        "JOIN academia.malla_curricular m "
        "ON m.id_malla = em.id_malla "

        "JOIN academia.carrera c "
        "ON c.id_carrera = m.id_carrera ";

}


// ==================================================
// ASIGNATURAS
// ==================================================

std::vector<Asignatura>
RepositorioAcademico::asignaturas() const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT "
        "id_asignatura, "
        "nombre, "
        "creditos "

        "FROM academia.asignatura "

        "ORDER BY nombre, id_asignatura"
    );

    std::vector<Asignatura> asignaturas;

    for (
        int i = 0;
        i < PQntuples(resultado.get());
        ++i
    ) {

        asignaturas.push_back(
            convertirAsignatura(resultado.get(), i)
        );
    }

    return asignaturas;
}


std::optional<Asignatura>
RepositorioAcademico::obtenerAsignatura(
    const std::string& idAsignatura
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT "
        "id_asignatura, "
        "nombre, "
        "creditos "

        "FROM academia.asignatura "

        "WHERE id_asignatura = $1",
        {
            idAsignatura
        }
    );

    if (PQntuples(resultado.get()) == 0) {

        return std::nullopt;
    }

    return convertirAsignatura(
        resultado.get(),
        0
    );
}


bool RepositorioAcademico::crearAsignatura(
    const Asignatura& asignatura
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.asignatura "
        "("
        "id_asignatura, "
        "nombre, "
        "creditos"
        ") "

        "VALUES ($1, $2, $3::smallint) "

        "RETURNING id_asignatura",
        {
            asignatura.idAsignatura,
            asignatura.nombre,
            std::to_string(asignatura.creditos)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioAcademico::editarAsignatura(
    const Asignatura& asignatura
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.asignatura "

        "SET nombre = $2, "
        "creditos = $3::smallint "

        "WHERE id_asignatura = $1 "

        "RETURNING id_asignatura",
        {
            asignatura.idAsignatura,
            asignatura.nombre,
            std::to_string(asignatura.creditos)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// MALLAS CURRICULARES
// ==================================================

std::vector<MallaCurricular>
RepositorioAcademico::mallas(
    const std::string& idCarrera
) const {

    ConexionPostgreSQL db;

    std::optional<std::string> filtroCarrera;

    if (!idCarrera.empty()) {

        filtroCarrera = idCarrera;
    }

    auto resultado = db.ejecutar(
        consultaMallas +

        "WHERE ("
        "    $1::integer IS NULL "
        "    OR m.id_carrera = $1::integer"
        ") "

        "ORDER BY "
        "c.nombre, "
        "m.anio_vigencia DESC, "
        "m.nombre, "
        "m.id_malla",

        {
            filtroCarrera
        }
    );

    std::vector<MallaCurricular> mallas;

    for (
        int i = 0;
        i < PQntuples(resultado.get());
        ++i
    ) {

        mallas.push_back(
            convertirMalla(resultado.get(), i)
        );
    }

    return mallas;
}


std::optional<MallaCurricular>
RepositorioAcademico::obtenerMalla(
    const std::string& idMalla
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        consultaMallas +

        "WHERE m.id_malla = $1::integer",

        {
            idMalla
        }
    );

    if (PQntuples(resultado.get()) == 0) {

        return std::nullopt;
    }

    return convertirMalla(
        resultado.get(),
        0
    );
}


bool RepositorioAcademico::crearMalla(
    const MallaCurricular& malla
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.malla_curricular "
        "("
        "nombre, "
        "anio_vigencia, "
        "cantidad_semestres, "
        "estado, "
        "id_carrera"
        ") "

        "SELECT "
        "$1, "
        "$2::smallint, "
        "$3::smallint, "
        "$4::boolean, "
        "c.id_carrera "

        "FROM academia.carrera c "

        "JOIN academia.facultad f "
        "ON f.id_facultad = c.id_facultad "

        "WHERE c.id_carrera = $5::integer "
        "AND c.estado = TRUE "
        "AND f.estado = TRUE "
        "AND $3::smallint > 0 "

        "RETURNING id_malla",

        {
            malla.nombre,
            std::to_string(malla.anioVigencia),
            std::to_string(malla.cantidadSemestres),
            booleanoSQL(malla.estado),
            malla.idCarrera
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// TRAYECTORIA ACADEMICA ACTUAL
// ==================================================

std::optional<EstudianteMalla>
RepositorioAcademico::trayectoriaActual(
    const std::string& rutEstudiante
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        consultaTrayectorias +

        "WHERE em.rut_estudiante = $1 "
        "AND em.fecha_termino IS NULL",

        {
            rutEstudiante
        }
    );

    if (PQntuples(resultado.get()) == 0) {

        return std::nullopt;
    }

    if (PQntuples(resultado.get()) != 1) {

        throw std::runtime_error(
            "El estudiante posee mas de una trayectoria abierta"
        );
    }

    return convertirTrayectoria(
        resultado.get(),
        0
    );
}


// ==================================================
// HISTORIAL DE TRAYECTORIAS
// ==================================================

std::vector<EstudianteMalla>
RepositorioAcademico::historialTrayectoria(
    const std::string& rutEstudiante
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        consultaTrayectorias +

        "WHERE em.rut_estudiante = $1 "

        "ORDER BY "
        "em.fecha_ingreso DESC, "
        "em.id_estudiante_malla DESC",

        {
            rutEstudiante
        }
    );

    std::vector<EstudianteMalla> historial;

    for (
        int i = 0;
        i < PQntuples(resultado.get());
        ++i
    ) {

        historial.push_back(
            convertirTrayectoria(resultado.get(), i)
        );
    }

    return historial;
}


// ==================================================
// ASIGNAR MALLA CURRICULAR A ESTUDIANTE
// ==================================================

bool RepositorioAcademico::asignarMalla(
    const std::string& rutEstudiante,
    const std::string& idMalla,
    const std::string& fechaIngreso
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.estudiante_malla "
        "("
        "rut_estudiante, "
        "id_malla, "
        "fecha_ingreso, "
        "fecha_termino, "
        "estado"
        ") "

        "SELECT "
        "e.rut, "
        "m.id_malla, "
        "$3::date, "
        "NULL, "
        "'Activo' "

        "FROM academia.estudiante e "

        "CROSS JOIN academia.malla_curricular m "

        "JOIN academia.carrera c "
        "ON c.id_carrera = m.id_carrera "

        "JOIN academia.facultad f "
        "ON f.id_facultad = c.id_facultad "

        "WHERE e.rut = $1 "
        "AND m.id_malla = $2::integer "

        "AND e.estado = TRUE "
        "AND m.estado = TRUE "
        "AND c.estado = TRUE "
        "AND f.estado = TRUE "

        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.estudiante_malla em "
        "    WHERE em.rut_estudiante = e.rut "
        "    AND em.fecha_termino IS NULL"
        ") "

        "RETURNING id_estudiante_malla",

        {
            rutEstudiante,
            idMalla,
            fechaIngreso
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// CAMBIAR ESTADO DE TRAYECTORIA
// ==================================================

bool RepositorioAcademico::cambiarEstadoTrayectoria(
    const std::string& idEstudianteMalla,
    const std::string& estado,
    const std::optional<std::string>& fechaTermino
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.estudiante_malla em "

        "SET estado = $2, "
        "fecha_termino = $3::date "

        "WHERE em.id_estudiante_malla = $1::integer "

        // Solo modificar trayectorias abiertas.
        "AND em.fecha_termino IS NULL "

        // Evitar modificaciones sin cambios.
        "AND em.estado IS DISTINCT FROM $2 "

        // Validar coherencia del estado y fecha.
        "AND ("

        "    ("
        "        $2 IN ('Activo', 'Suspendido') "
        "        AND $3::date IS NULL"
        "    ) "

        "    OR "

        "    ("
        "        $2 IN ("
        "            'Retirado', "
        "            'Egresado', "
        "            'Transferido'"
        "        ) "
        "        AND $3::date IS NOT NULL "
        "        AND $3::date >= em.fecha_ingreso"
        "    )"

        ") "

        // Para reactivar una trayectoria,
        // verificar que sus entidades esten activas.
        "AND ("
        "    $2 <> 'Activo' "

        "    OR EXISTS ("

        "        SELECT 1 "

        "        FROM academia.estudiante e "

        "        CROSS JOIN academia.malla_curricular m "

        "        JOIN academia.carrera c "
        "        ON c.id_carrera = m.id_carrera "

        "        JOIN academia.facultad f "
        "        ON f.id_facultad = c.id_facultad "

        "        WHERE e.rut = em.rut_estudiante "
        "        AND m.id_malla = em.id_malla "

        "        AND e.estado = TRUE "
        "        AND m.estado = TRUE "
        "        AND c.estado = TRUE "
        "        AND f.estado = TRUE"

        "    )"

        ") "

        "RETURNING em.id_estudiante_malla",

        {
            idEstudianteMalla,
            estado,
            fechaTermino
        }
    );

    return PQntuples(resultado.get()) == 1;
}