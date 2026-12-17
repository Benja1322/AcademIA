
#include "ConexionPostgreSQL.hpp"
#include "../funcionarios/config/Entorno.h"
#include <string>

ConexionPostgreSQL::ConexionPostgreSQL() {

    const std::string host =
        Entorno::obtener("DB_HOST", "127.0.0.1");

    const std::string puerto =
        Entorno::obtener("DB_PORT", "5432");

    const std::string baseDatos =
        Entorno::obtener("DB_NAME", "academia_pruebas");

    const std::string usuario =
        Entorno::obtener("DB_USER", "postgres");

    const std::string contrasena =
        Entorno::obtener("DB_PASSWORD");

    const char* keys[] = {
        "host",
        "port",
        "dbname",
        "user",
        "password",
        "connect_timeout",
        "client_encoding",
        "options",
        nullptr
    };

    const char* values[] = {
        host.c_str(),
        puerto.c_str(),
        baseDatos.c_str(),
        usuario.c_str(),
        contrasena.c_str(),
        "5",
        "UTF8",
        "-c DateStyle=ISO -c search_path=academia",
        nullptr
    };

    conexion_ = PQconnectdbParams(keys, values, 0);

    if (!conexion_ || PQstatus(conexion_) != CONNECTION_OK) {

        std::string error = conexion_
            ? PQerrorMessage(conexion_)
            : "Sin memoria para abrir conexion";

        if (conexion_) {
            PQfinish(conexion_);
        }

        conexion_ = nullptr;

        throw ErrorBaseDatos(
            "No se pudo conectar a PostgreSQL: " + error,
            "08006"
        );
    }
}

ConexionPostgreSQL::~ConexionPostgreSQL() {

    if (conexion_) {
        PQfinish(conexion_);
    }
}

ConexionPostgreSQL::Resultado ConexionPostgreSQL::ejecutar(
    const std::string& sql,
    const std::vector<std::optional<std::string>>& parametros
) {

    std::vector<const char*> valores;

    valores.reserve(parametros.size());

    for (const auto& p : parametros) {
        valores.push_back(p ? p->c_str() : nullptr);
    }

    Resultado resultado(
        PQexecParams(
            conexion_,
            sql.c_str(),
            static_cast<int>(valores.size()),
            nullptr,
            valores.empty() ? nullptr : valores.data(),
            nullptr,
            nullptr,
            0
        ),
        &PQclear
    );

    if (!resultado) {
        throw ErrorBaseDatos(
            PQerrorMessage(conexion_),
            "XX000"
        );
    }

    auto status = PQresultStatus(resultado.get());

    if (
        status != PGRES_TUPLES_OK &&
        status != PGRES_COMMAND_OK
    ) {

        const char* code = PQresultErrorField(
            resultado.get(),
            PG_DIAG_SQLSTATE
        );

        std::string codigo = code ? code : "XX000";
        std::string mensaje;

        if (codigo == "23505") {
            mensaje =
                "Ya existe un registro con la misma clave o valor unico.";
        }
        else if (codigo == "23503") {
            mensaje =
                "La operacion incumple una relacion entre registros.";
        }
        else if (codigo == "23514") {
            mensaje =
                "La operacion incumple una restriccion de la base de datos.";
        }
        else if (codigo == "22007" || codigo == "22008") {
            mensaje = "Formato de fecha incorrecto.";
        }
        else {
            mensaje = PQresultErrorMessage(resultado.get());
        }

        throw ErrorBaseDatos(mensaje, codigo);
    }

    return resultado;
}
