#include "RepositorioEstudiantes.hpp"
#include "../database/ConexionPostgreSQL.hpp"
#include "../seguridad_academica/AlcanceCarrera.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include <ctime>

using Param = std::optional<std::string>;

namespace {

    std::string campo(
        PGresult* resultado,
        int fila,
        int columna
    ) {
        return PQgetisnull(resultado, fila, columna)
            ? ""
            : PQgetvalue(resultado, fila, columna);
    }

    Param campoOpcional(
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


    // ==================================================
    // CAMPOS PERSONALES Y ACADEMICOS
    // ==================================================

    const std::string campos =
        " e.rut, "
        " e.nombres, "
        " e.apellido_paterno, "
        " e.apellido_materno, "
        " e.fecha_nacimiento::text, "
        " e.genero, "
        " e.correo_institucional, "
        " e.telefono, "
        " e.estado, "
        " c.id_carrera::text, "
        " c.nombre ";


    // ==================================================
    // RELACIONES ACADEMICAS
    // ==================================================

    const std::string tablas =

        " FROM academia.estudiante e "

        " LEFT JOIN academia.estudiante_malla em "
        "   ON em.rut_estudiante = e.rut "
        "   AND em.fecha_termino IS NULL "

        " LEFT JOIN academia.malla_curricular m "
        "   ON m.id_malla = em.id_malla "

        " LEFT JOIN academia.carrera c "
        "   ON c.id_carrera = m.id_carrera ";


    // ==================================================
    // CONVERTIR RESULTADOS EN OBJETOS ESTUDIANTE
    // ==================================================

    std::vector<Estudiante> parsear(
        PGresult* resultado
    ) {
        std::vector<Estudiante> estudiantes;

        for (
            int i = 0;
            i < PQntuples(resultado);
            ++i
        ) {
            DatosEstudiante datos;

            datos.rut =
                campo(resultado, i, 0);

            datos.nombres =
                campo(resultado, i, 1);

            datos.apellidoPaterno =
                campo(resultado, i, 2);

            datos.apellidoMaterno =
                campoOpcional(resultado, i, 3);

            datos.fechaNacimiento =
                campo(resultado, i, 4);

            datos.genero =
                campoOpcional(resultado, i, 5);

            datos.correoInstitucional =
                campo(resultado, i, 6);

            datos.telefono =
                campoOpcional(resultado, i, 7);

            datos.estado =
                campoBooleano(resultado, i, 8);

            // Informacion academica opcional.

            datos.idCarrera =
                campoOpcional(resultado, i, 9);

            datos.nombreCarrera =
                campoOpcional(resultado, i, 10);

            estudiantes.emplace_back(datos);
        }

        return estudiantes;
    }


    bool identificadorValido(
        const std::string& identificador
    ) {
        return !identificador.empty() &&
            identificador.front() != '0' &&
            identificador.find_first_not_of(
                "0123456789"
            ) == std::string::npos;
    }

}


// ==================================================
// VERIFICAR EXISTENCIA DE RUT
// ==================================================

bool RepositorioEstudiantes::existeRut(
    const std::string& rut
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT 1 "
        "FROM academia.estudiante "
        "WHERE rut = $1 "
        "LIMIT 1",
        {rut}
    );

    return PQntuples(resultado.get()) > 0;
}


// ==================================================
// VERIFICAR EXISTENCIA DE CORREO
// ==================================================

bool RepositorioEstudiantes::existeCorreo(
    const std::string& correo,
    const std::string& rutExcluir
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT 1 "
        "FROM academia.estudiante "
        "WHERE LOWER(correo_institucional) = LOWER($1) "
        "AND rut <> $2 "
        "LIMIT 1",
        {
            correo,
            rutExcluir
        }
    );

    return PQntuples(resultado.get()) > 0;
}


// ==================================================
// REGISTRAR ESTUDIANTE
// ==================================================

bool RepositorioEstudiantes::insertar(
    const Estudiante& estudiante
) const {

    const auto datos = estudiante.obtenerDatos();

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "INSERT INTO academia.estudiante ("
        " rut, "
        " nombres, "
        " apellido_paterno, "
        " apellido_materno, "
        " fecha_nacimiento, "
        " genero, "
        " correo_institucional, "
        " telefono, "
        " estado "
        ") VALUES ("
        " $1, $2, $3, $4, $5::date, "
        " $6, $7, $8, $9::boolean "
        ") "
        "RETURNING rut",
        {
            datos.rut,
            datos.nombres,
            datos.apellidoPaterno,
            datos.apellidoMaterno,
            datos.fechaNacimiento,
            datos.genero,
            datos.correoInstitucional,
            datos.telefono,
            booleanoSQL(datos.estado)
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// OBTENER ESTUDIANTE POR RUT
// ==================================================

std::optional<Estudiante>
RepositorioEstudiantes::obtenerPorRut(
    const std::string& rut
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "SELECT " + campos + tablas +

        "WHERE e.rut = $1",

        {rut}
    );

    auto estudiantes = parsear(resultado.get());

    if (estudiantes.empty()) {
        return std::nullopt;
    }

    return estudiantes.front();
}


// ==================================================
// BUSQUEDA GENERAL
// ==================================================

std::vector<Estudiante>
RepositorioEstudiantes::buscarGeneral(
    const std::string& criterio
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "SELECT " + campos + tablas +

        "WHERE ("
        " $1 = '' "
        " OR e.rut ILIKE '%' || $1 || '%' "
        " OR e.nombres ILIKE '%' || $1 || '%' "
        " OR e.apellido_paterno ILIKE '%' || $1 || '%' "
        " OR e.apellido_materno ILIKE '%' || $1 || '%' "
        " OR e.correo_institucional ILIKE '%' || $1 || '%' "
        " OR c.nombre ILIKE '%' || $1 || '%' "
        " OR c.id_carrera::text = $1 "
        ") "

        "ORDER BY "
        " e.apellido_paterno, "
        " e.nombres, "
        " e.rut "

        "LIMIT 50",

        {criterio}
    );

    return parsear(resultado.get());
}


// ==================================================
// BUSQUEDA AVANZADA
// ==================================================

std::vector<Estudiante>
RepositorioEstudiantes::buscarAvanzada(
    const FiltrosEstudiante& filtros,
    std::size_t pagina
) const {

    if (pagina < 1 || pagina > 100000) {
        throw std::invalid_argument(
            "Pagina fuera de rango."
        );
    }

    Param estado = std::nullopt;

    if (filtros.estado == "Activo") {
        estado = "true";
    }
    else if (filtros.estado == "Inactivo") {
        estado = "false";
    }
    else if (!filtros.estado.empty()) {
        throw std::invalid_argument(
            "Filtro de estado invalido."
        );
    }

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "SELECT " + campos + tablas +

        // Filtro por RUT.

        "WHERE ("
        " $1 = '' "
        " OR e.rut ILIKE '%' || $1 || '%' "
        ") "

        // Filtro por nombre.

        "AND ("
        " $2 = '' "
        " OR e.nombres ILIKE '%' || $2 || '%' "
        " OR e.apellido_paterno ILIKE '%' || $2 || '%' "
        " OR e.apellido_materno ILIKE '%' || $2 || '%' "
        ") "

        // Filtro por apellido paterno.

        "AND ("
        " $3 = '' "
        " OR e.apellido_paterno ILIKE '%' || $3 || '%' "
        ") "

        // Filtro por apellido materno.

        "AND ("
        " $4 = '' "
        " OR e.apellido_materno ILIKE '%' || $4 || '%' "
        ") "

        // Filtro por estado.

        "AND ("
        " $5::boolean IS NULL "
        " OR e.estado = $5::boolean "
        ") "

        // Filtro por carrera vigente.

        "AND ("
        " $6 = '' "
        " OR c.id_carrera::text = $6 "
        " OR c.nombre ILIKE '%' || $6 || '%' "
        ") "

        // Alcance por carrera (solo Jefe de Carrera).
        "AND ("
        " $8::int[] IS NULL "
        " OR " + AlcanceCarrera::sqlEstudiante("e.rut", "$8") +
        " OR " + AlcanceCarrera::sqlExcepcionSinMalla("e.rut") +
        ") "

        // Ordenamiento de resultados.

        "ORDER BY "
        " e.apellido_paterno, "
        " e.nombres, "
        " e.rut "

        // Paginacion.

        "LIMIT 50 "
        "OFFSET $7::bigint",

        {
            filtros.rut,
            filtros.nombres,
            filtros.apellidoPaterno,
            filtros.apellidoMaterno,
            estado,
            filtros.carrera,
            std::to_string((pagina - 1) * 50),
            filtros.alcanceCarreras
        }
    );

    return parsear(resultado.get());
}


// ==================================================
// ACTUALIZAR DATOS PERSONALES
// ==================================================

bool RepositorioEstudiantes::actualizar(
    const std::string& rut,
    const DatosEstudiante& datos
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "UPDATE academia.estudiante SET "

        " nombres = $2, "
        " apellido_paterno = $3, "
        " apellido_materno = $4, "
        " fecha_nacimiento = $5::date, "
        " genero = $6, "
        " correo_institucional = $7, "
        " telefono = $8 "

        "WHERE rut = $1 "

        "RETURNING rut",

        {
            rut,
            datos.nombres,
            datos.apellidoPaterno,
            datos.apellidoMaterno,
            datos.fechaNacimiento,
            datos.genero,
            datos.correoInstitucional,
            datos.telefono
        }
    );

    return PQntuples(resultado.get()) == 1;
}


// ==================================================
// CAMBIAR ESTADO DEL ESTUDIANTE
// ==================================================

bool RepositorioEstudiantes::cambiarEstado(
    const std::string& rut,
    bool nuevoEstado,
    const std::string& motivo,
    const std::string& idUsuarioResponsable
) const {

    if (!identificadorValido(idUsuarioResponsable)) {
        throw std::invalid_argument(
            "Identificador de usuario invalido."
        );
    }

    ConexionPostgreSQL db;

    db.ejecutar("BEGIN");

    try {

        // Bloquear al estudiante durante la operacion.

        auto anterior = db.ejecutar(
            "SELECT estado "
            "FROM academia.estudiante "
            "WHERE rut = $1 "
            "FOR UPDATE",
            {rut}
        );

        if (PQntuples(anterior.get()) == 0) {

            db.ejecutar("ROLLBACK");

            return false;
        }

        bool estadoAnterior =
            campoBooleano(anterior.get(), 0, 0);

        if (estadoAnterior == nuevoEstado) {

            db.ejecutar("ROLLBACK");

            return false;
        }

        // Identificar el ultimo registro del historial
        // antes de ejecutar el cambio.

        auto historialAnterior = db.ejecutar(
            "SELECT COALESCE(MAX(id_historial), 0)::text "
            "FROM academia.historial_estado_estudiante "
            "WHERE rut_estudiante = $1",
            {rut}
        );

        const std::string ultimoId =
            campo(historialAnterior.get(), 0, 0);

        // El trigger registra automaticamente el cambio.

        auto actualizado = db.ejecutar(
            "UPDATE academia.estudiante "
            "SET estado = $2::boolean "
            "WHERE rut = $1 "
            "RETURNING rut",
            {
                rut,
                booleanoSQL(nuevoEstado)
            }
        );

        if (PQntuples(actualizado.get()) != 1) {
            throw std::runtime_error(
                "No se pudo actualizar el estado."
            );
        }

        // Completar el registro generado por el trigger.

        Param motivoSQL = motivo.empty()
            ? std::nullopt
            : Param(motivo);

        auto historialActualizado = db.ejecutar(

            "UPDATE academia.historial_estado_estudiante "

            "SET id_usuario = $2::integer, "
            "    motivo = $3 "

            "WHERE rut_estudiante = $1 "
            "AND id_historial > $4::integer "
            "AND estado_anterior = $5::boolean "
            "AND estado_nuevo = $6::boolean "
            "AND id_usuario IS NULL "

            "RETURNING id_historial",

            {
                rut,
                idUsuarioResponsable,
                motivoSQL,
                ultimoId,
                booleanoSQL(estadoAnterior),
                booleanoSQL(nuevoEstado)
            }
        );

        if (
            PQntuples(historialActualizado.get()) != 1
        ) {
            throw std::runtime_error(
                "No se pudo completar el historial."
            );
        }

        db.ejecutar("COMMIT");

        return true;

    }
    catch (...) {

        try {
            db.ejecutar("ROLLBACK");
        }
        catch (...) {
            // Conservar la excepcion original.
        }

        throw;
    }
}


// ==================================================
// CONSULTAR HISTORIAL
// ==================================================

std::vector<HistorialEstado>
RepositorioEstudiantes::historial(
    const std::string& rut
) const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(

        "SELECT "
        " rut_estudiante, "
        " estado_anterior, "
        " estado_nuevo, "
        " motivo, "
        " id_usuario::text, "
        " EXTRACT(EPOCH FROM fecha_cambio)::bigint "

        "FROM academia.historial_estado_estudiante "

        "WHERE rut_estudiante = $1 "

        "ORDER BY fecha_cambio DESC, "
        "         id_historial DESC",

        {rut}
    );

    std::vector<HistorialEstado> salida;

    for (
        int i = 0;
        i < PQntuples(resultado.get());
        ++i
    ) {
        HistorialEstado historial;

        historial.rutEstudiante =
            campo(resultado.get(), i, 0);

        historial.estadoAnterior =
            campoBooleano(resultado.get(), i, 1)
                ? "Activo"
                : "Inactivo";

        historial.estadoNuevo =
            campoBooleano(resultado.get(), i, 2)
                ? "Activo"
                : "Inactivo";

        historial.motivo =
            campo(resultado.get(), i, 3);

        historial.usuarioResponsable =
            campo(resultado.get(), i, 4);

        historial.fechaCambio =
            static_cast<std::time_t>(
                std::stoll(
                    campo(resultado.get(), i, 5)
                )
            );

        salida.push_back(historial);
    }

    return salida;
}


// ==================================================
// CONSULTAR CATALOGO DE CARRERAS
// ==================================================

std::vector<CarreraBasica>
RepositorioEstudiantes::carreras() const {

    ConexionPostgreSQL db;

    auto resultado = db.ejecutar(
        "SELECT id_carrera::text, nombre "
        "FROM academia.carrera "
        "ORDER BY nombre, id_carrera"
    );

    std::vector<CarreraBasica> carreras;

    for (
        int i = 0;
        i < PQntuples(resultado.get());
        ++i
    ) {
        carreras.push_back({
            campo(resultado.get(), i, 0),
            campo(resultado.get(), i, 1)
        });
    }

    return carreras;
}