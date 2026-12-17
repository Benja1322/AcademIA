#include "RepositorioCatalogos.hpp"
#include "../database/ConexionPostgreSQL.hpp"

#include <string>
#include <optional>
#include <vector>
#include <stdexcept>

namespace {

    std::string campo(PGresult* r, int fila, int columna) {

        if (PQgetisnull(r, fila, columna)) {
            return "";
        }

        return PQgetvalue(r, fila, columna);
    }


    std::optional<std::string> campoOpcional(
        PGresult* r,
        int fila,
        int columna
    ) {

        if (PQgetisnull(r, fila, columna)) {
            return std::nullopt;
        }

        return std::string(PQgetvalue(r, fila, columna));
    }


    int campoEntero(PGresult* r, int fila, int columna) {

        return std::stoi(campo(r, fila, columna));
    }


    bool campoBooleano(PGresult* r, int fila, int columna) {

        return campo(r, fila, columna) == "t";
    }


    std::string booleanoSQL(bool valor) {

        return valor ? "true" : "false";
    }


    std::vector<RamoMalla> consultarRamos(
        ConexionPostgreSQL& db,
        const std::string& idMalla
    ) {

        auto resultado = db.ejecutar(
            "SELECT "
            "rm.id_ramo::text, "
            "rm.id_malla::text, "
            "rm.id_asignatura, "
            "a.nombre, "
            "rm.numero_semestre, "
            "rm.tipo_ramo, "
            "a.creditos "
            "FROM academia.ramo_malla rm "
            "JOIN academia.asignatura a "
            "ON a.id_asignatura = rm.id_asignatura "
            "WHERE rm.id_malla = $1::integer "
            "ORDER BY rm.numero_semestre, a.nombre, rm.id_ramo",
            {idMalla}
        );

        std::vector<RamoMalla> ramos;

        for (int i = 0; i < PQntuples(resultado.get()); ++i) {

            RamoMalla ramo;

            ramo.idRamo = campo(resultado.get(), i, 0);
            ramo.idMalla = campo(resultado.get(), i, 1);
            ramo.idAsignatura = campo(resultado.get(), i, 2);
            ramo.nombre = campo(resultado.get(), i, 3);
            ramo.numeroSemestre = campoEntero(resultado.get(), i, 4);
            ramo.tipoRamo = campo(resultado.get(), i, 5);
            ramo.creditos = campoEntero(resultado.get(), i, 6);

            ramos.push_back(ramo);
        }

        return ramos;
    }

}


// ==================================================
// FACULTADES
// ==================================================

std::vector<FacultadAcademica>
RepositorioCatalogos::facultades() const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT id_facultad::text, nombre, estado "
        "FROM academia.facultad "
        "ORDER BY nombre, id_facultad"
    );

    std::vector<FacultadAcademica> facultades;

    for (int i = 0; i < PQntuples(resultado.get()); ++i) {

        FacultadAcademica facultad;

        facultad.id = campo(resultado.get(), i, 0);
        facultad.nombre = campo(resultado.get(), i, 1);
        facultad.estado = campoBooleano(resultado.get(), i, 2);

        facultades.push_back(facultad);
    }

    return facultades;
}


bool RepositorioCatalogos::crearFacultad(
    const FacultadAcademica& facultad
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.facultad "
        "(nombre, estado) "
        "VALUES ($1, TRUE) "
        "RETURNING id_facultad",
        {facultad.nombre}
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioCatalogos::editarFacultad(
    const FacultadAcademica& facultad
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.facultad "
        "SET nombre = $2 "
        "WHERE id_facultad = $1::integer "
        "RETURNING id_facultad",
        {
            facultad.id,
            facultad.nombre
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioCatalogos::cambiarEstadoFacultad(
    const std::string& id,
    bool estado
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.facultad "
        "SET estado = $2::boolean "
        "WHERE id_facultad = $1::integer "
        "AND estado IS DISTINCT FROM $2::boolean "
        "RETURNING id_facultad",
        {
            id,
            booleanoSQL(estado)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// CARRERAS
// ==================================================

std::vector<CarreraAcademica>
RepositorioCatalogos::carreras() const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT "
        "c.id_carrera::text, "
        "c.nombre, "
        "c.id_facultad::text, "
        "f.nombre, "
        "c.estado "
        "FROM academia.carrera c "
        "JOIN academia.facultad f "
        "ON f.id_facultad = c.id_facultad "
        "ORDER BY c.nombre, c.id_carrera"
    );

    std::vector<CarreraAcademica> carreras;

    for (int i = 0; i < PQntuples(resultado.get()); ++i) {

        CarreraAcademica carrera;

        carrera.id = campo(resultado.get(), i, 0);
        carrera.nombre = campo(resultado.get(), i, 1);
        carrera.idFacultad = campo(resultado.get(), i, 2);
        carrera.nombreFacultad = campo(resultado.get(), i, 3);
        carrera.estado = campoBooleano(resultado.get(), i, 4);

        carreras.push_back(carrera);
    }

    return carreras;
}


bool RepositorioCatalogos::crearCarrera(
    const CarreraAcademica& carrera
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.carrera "
        "(nombre, estado, id_facultad) "
        "VALUES ($1, TRUE, $2::integer) "
        "RETURNING id_carrera",
        {
            carrera.nombre,
            carrera.idFacultad
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioCatalogos::editarCarrera(
    const CarreraAcademica& carrera
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.carrera "
        "SET nombre = $2, "
        "id_facultad = $3::integer "
        "WHERE id_carrera = $1::integer "
        "RETURNING id_carrera",
        {
            carrera.id,
            carrera.nombre,
            carrera.idFacultad
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioCatalogos::cambiarEstadoCarrera(
    const std::string& id,
    bool estado
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.carrera "
        "SET estado = $2::boolean "
        "WHERE id_carrera = $1::integer "
        "AND estado IS DISTINCT FROM $2::boolean "
        "RETURNING id_carrera",
        {
            id,
            booleanoSQL(estado)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// MALLAS CURRICULARES
// ==================================================

bool RepositorioCatalogos::actualizarMalla(
    const std::string& idMalla,
    const std::string& nombre,
    int anioVigencia,
    int cantidadSemestres,
    bool estado
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.malla_curricular m "
        "SET nombre = $2, "
        "anio_vigencia = $3::smallint, "
        "cantidad_semestres = $4::smallint, "
        "estado = $5::boolean "
        "WHERE m.id_malla = $1::integer "
        "AND $4::smallint > 0 "
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.ramo_malla rm "
        "    WHERE rm.id_malla = m.id_malla "
        "    AND rm.numero_semestre > $4::smallint"
        ") "
        "RETURNING m.id_malla",
        {
            idMalla,
            nombre,
            std::to_string(anioVigencia),
            std::to_string(cantidadSemestres),
            booleanoSQL(estado)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// RAMOS DE LA MALLA CURRICULAR
// ==================================================

std::vector<RamoMalla>
RepositorioCatalogos::ramosMalla(
    const std::string& idMalla
) const {

    ConexionPostgreSQL db;

    return consultarRamos(db, idMalla);
}


bool RepositorioCatalogos::asociarAsignatura(
    const std::string& idMalla,
    const std::string& idAsignatura,
    int numeroSemestre,
    const std::string& tipoRamo
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.ramo_malla "
        "(id_malla, id_asignatura, numero_semestre, tipo_ramo) "
        "SELECT "
        "m.id_malla, "
        "a.id_asignatura, "
        "$3::smallint, "
        "$4 "
        "FROM academia.malla_curricular m "
        "CROSS JOIN academia.asignatura a "
        "WHERE m.id_malla = $1::integer "
        "AND a.id_asignatura = $2 "
        "AND m.estado = TRUE "
        "AND $3::smallint BETWEEN 1 AND m.cantidad_semestres "
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.ramo_malla rm "
        "    WHERE rm.id_malla = m.id_malla "
        "    AND rm.id_asignatura = a.id_asignatura"
        ") "
        "RETURNING id_ramo",
        {
            idMalla,
            idAsignatura,
            std::to_string(numeroSemestre),
            tipoRamo
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioCatalogos::editarRamoMalla(
    const std::string& idMalla,
    const std::string& idRamo,
    int numeroSemestre,
    const std::string& tipoRamo
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.ramo_malla rm "
        "SET numero_semestre = $3::smallint, "
        "tipo_ramo = $4 "
        "FROM academia.malla_curricular m "
        "WHERE rm.id_malla = m.id_malla "
        "AND rm.id_malla = $1::integer "
        "AND rm.id_ramo = $2::integer "
        "AND m.estado = TRUE "
        "AND $3::smallint BETWEEN 1 AND m.cantidad_semestres "

        // Verificar los prerrequisitos del ramo.
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.prerrequisito p "
        "    JOIN academia.ramo_malla previo "
        "    ON previo.id_ramo = p.id_ramo_requerido "
        "    WHERE p.id_ramo = rm.id_ramo "
        "    AND previo.numero_semestre >= $3::smallint"
        ") "

        // Verificar los ramos que dependen de este.
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.prerrequisito p "
        "    JOIN academia.ramo_malla posterior "
        "    ON posterior.id_ramo = p.id_ramo "
        "    WHERE p.id_ramo_requerido = rm.id_ramo "
        "    AND posterior.numero_semestre <= $3::smallint"
        ") "

        "RETURNING rm.id_ramo",
        {
            idMalla,
            idRamo,
            std::to_string(numeroSemestre),
            tipoRamo
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioCatalogos::quitarAsignatura(
    const std::string& idMalla,
    const std::string& idRamo
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "DELETE FROM academia.ramo_malla rm "
        "WHERE rm.id_malla = $1::integer "
        "AND rm.id_ramo = $2::integer "

        // No eliminar ramos relacionados con prerrequisitos.
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.prerrequisito p "
        "    WHERE p.id_ramo = rm.id_ramo "
        "    OR p.id_ramo_requerido = rm.id_ramo"
        ") "

        // No eliminar ramos de mallas con trayectoria registrada.
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM academia.estudiante_malla em "
        "    WHERE em.id_malla = rm.id_malla"
        ") "

        "RETURNING rm.id_ramo",
        {
            idMalla,
            idRamo
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// PRERREQUISITOS
// ==================================================

std::vector<PrerrequisitoMalla>
RepositorioCatalogos::prerrequisitos(
    const std::string& idMalla
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT "
        "p.id_ramo::text, "
        "a.nombre, "
        "p.id_ramo_requerido::text, "
        "ar.nombre "
        "FROM academia.prerrequisito p "

        "JOIN academia.ramo_malla rm "
        "ON rm.id_ramo = p.id_ramo "

        "JOIN academia.asignatura a "
        "ON a.id_asignatura = rm.id_asignatura "

        "JOIN academia.ramo_malla requerido "
        "ON requerido.id_ramo = p.id_ramo_requerido "

        "JOIN academia.asignatura ar "
        "ON ar.id_asignatura = requerido.id_asignatura "

        "WHERE rm.id_malla = $1::integer "
        "AND requerido.id_malla = $1::integer "
        "ORDER BY a.nombre, ar.nombre",
        {idMalla}
    );

    std::vector<PrerrequisitoMalla> prerrequisitos;

    for (int i = 0; i < PQntuples(resultado.get()); ++i) {

        PrerrequisitoMalla prerrequisito;

        prerrequisito.idRamo = campo(resultado.get(), i, 0);
        prerrequisito.nombreRamo = campo(resultado.get(), i, 1);

        prerrequisito.idRamoRequerido =
            campo(resultado.get(), i, 2);

        prerrequisito.nombreRamoRequerido =
            campo(resultado.get(), i, 3);

        prerrequisitos.push_back(prerrequisito);
    }

    return prerrequisitos;
}


bool RepositorioCatalogos::crearPrerrequisito(
    const std::string& idMalla,
    const std::string& idRamo,
    const std::string& idRamoRequerido
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.prerrequisito "
        "(id_ramo, id_ramo_requerido) "

        "SELECT rm.id_ramo, previo.id_ramo "
        "FROM academia.ramo_malla rm "

        "JOIN academia.ramo_malla previo "
        "ON previo.id_malla = rm.id_malla "

        "WHERE rm.id_malla = $1::integer "
        "AND rm.id_ramo = $2::integer "
        "AND previo.id_ramo = $3::integer "
        "AND rm.id_ramo <> previo.id_ramo "
        "AND previo.numero_semestre < rm.numero_semestre "

        "ON CONFLICT (id_ramo, id_ramo_requerido) "
        "DO NOTHING "

        "RETURNING id_ramo",
        {
            idMalla,
            idRamo,
            idRamoRequerido
        }
    );

    return PQntuples(resultado.get()) == 1;
}


bool RepositorioCatalogos::eliminarPrerrequisito(
    const std::string& idMalla,
    const std::string& idRamo,
    const std::string& idRamoRequerido
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "DELETE FROM academia.prerrequisito p "

        "USING academia.ramo_malla rm, "
        "academia.ramo_malla previo "

        "WHERE p.id_ramo = rm.id_ramo "
        "AND p.id_ramo_requerido = previo.id_ramo "
        "AND rm.id_malla = $1::integer "
        "AND previo.id_malla = $1::integer "
        "AND p.id_ramo = $2::integer "
        "AND p.id_ramo_requerido = $3::integer "

        "RETURNING p.id_ramo",
        {
            idMalla,
            idRamo,
            idRamoRequerido
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// CREDITOS DE ASIGNATURAS
// ==================================================

bool RepositorioCatalogos::definirCreditos(
    const std::string& idAsignatura,
    int creditos
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "UPDATE academia.asignatura "
        "SET creditos = $2::smallint "
        "WHERE id_asignatura = $1 "
        "RETURNING id_asignatura",
        {
            idAsignatura,
            std::to_string(creditos)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// FICHA ACADEMICA
// ==================================================

std::optional<FichaAcademica>
RepositorioCatalogos::ficha(
    const std::string& rut
) const {

    ConexionPostgreSQL db;

    db.ejecutar(
        "BEGIN TRANSACTION "
        "ISOLATION LEVEL REPEATABLE READ READ ONLY"
    );

    try {

        auto resultado = db.ejecutar(
            "SELECT "
            "e.rut, "
            "e.nombres, "
            "e.apellido_paterno, "
            "e.apellido_materno, "
            "e.correo_institucional, "
            "e.estado, "
            "em.id_estudiante_malla::text, "
            "c.id_carrera::text, "
            "c.nombre, "
            "f.id_facultad::text, "
            "f.nombre, "
            "m.id_malla::text, "
            "m.nombre, "
            "em.fecha_ingreso::text, "
            "em.estado "

            "FROM academia.estudiante e "

            "LEFT JOIN academia.estudiante_malla em "
            "ON em.rut_estudiante = e.rut "
            "AND em.fecha_termino IS NULL "

            "LEFT JOIN academia.malla_curricular m "
            "ON m.id_malla = em.id_malla "

            "LEFT JOIN academia.carrera c "
            "ON c.id_carrera = m.id_carrera "

            "LEFT JOIN academia.facultad f "
            "ON f.id_facultad = c.id_facultad "

            "WHERE e.rut = $1",
            {rut}
        );

        if (PQntuples(resultado.get()) == 0) {

            db.ejecutar("COMMIT");

            return std::nullopt;
        }

        if (PQntuples(resultado.get()) != 1) {

            throw std::runtime_error(
                "El estudiante posee mas de una trayectoria abierta"
            );
        }

        FichaAcademica ficha;

        ficha.rut = campo(resultado.get(), 0, 0);
        ficha.nombres = campo(resultado.get(), 0, 1);
        ficha.apellidoPaterno = campo(resultado.get(), 0, 2);

        ficha.apellidoMaterno =
            campoOpcional(resultado.get(), 0, 3);

        ficha.correo = campo(resultado.get(), 0, 4);
        ficha.estado = campoBooleano(resultado.get(), 0, 5);

        ficha.idEstudianteMalla =
            campoOpcional(resultado.get(), 0, 6);

        ficha.idCarrera =
            campoOpcional(resultado.get(), 0, 7);

        ficha.nombreCarrera =
            campoOpcional(resultado.get(), 0, 8);

        ficha.idFacultad =
            campoOpcional(resultado.get(), 0, 9);

        ficha.nombreFacultad =
            campoOpcional(resultado.get(), 0, 10);

        ficha.idMalla =
            campoOpcional(resultado.get(), 0, 11);

        ficha.nombreMalla =
            campoOpcional(resultado.get(), 0, 12);

        ficha.fechaIngreso =
            campoOpcional(resultado.get(), 0, 13);

        ficha.estadoTrayectoria =
            campoOpcional(resultado.get(), 0, 14);

        if (ficha.idMalla.has_value()) {

            ficha.ramosMalla = consultarRamos(
                db,
                ficha.idMalla.value()
            );
        }

        db.ejecutar("COMMIT");

        return ficha;

    } catch (...) {

        try {

            db.ejecutar("ROLLBACK");

        } catch (...) {
            // Conservar la excepcion original.
        }

        throw;
    }
}