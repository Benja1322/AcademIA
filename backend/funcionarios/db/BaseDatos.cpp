
#include "db/BaseDatos.h"

#include <vector>

#include "config/Entorno.h"
#include "util/Registro.h"

using nlohmann::json;

namespace {

// Formato conninfo de libpq:
// valores con comillas y barras escapadas.
std::string entreComillas(const std::string& valor) {

    std::string salida = "'";

    for (char c : valor) {

        if (c == '\'' || c == '\\') {
            salida += '\\';
        }

        salida += c;
    }

    return salida + "'";
}

// OID de los tipos de PostgreSQL.
constexpr pqxx::oid
    BOOL = 16,
    INT8 = 20,
    INT2 = 21,
    INT4 = 23,
    OID = 26,
    JSON = 114,
    FLOAT4 = 700,
    FLOAT8 = 701,
    NUMERIC = 1700,
    JSONB = 3802;

} // namespace

BaseDatos::BaseDatos() {

    const std::vector<
        std::pair<std::string, std::string>
    > parametros = {

        {
            "host",
            Entorno::obtener("DB_HOST", "127.0.0.1")
        },
        {
            "port",
            Entorno::obtener("DB_PORT", "5432")
        },
        {
            "dbname",
            Entorno::obtener("DB_NAME", "academia_pruebas")
        },
        {
            "user",
            Entorno::obtener("DB_USER", "postgres")
        },
        {
            "password",
            Entorno::obtener("DB_PASSWORD")
        }
    };

    for (const auto& [clave, valor] : parametros) {

        if (!valor.empty()) {

            cadenaConexion_ +=
                clave + "=" + entreComillas(valor) + " ";
        }
    }

    cadenaConexion_ +=
        "connect_timeout=5 "
        "client_encoding=UTF8 "
        "options='-c DateStyle=ISO -c search_path=academia'";
}

pqxx::connection BaseDatos::conectar() const {

    return pqxx::connection(cadenaConexion_);
}

bool BaseDatos::probarConexion() const {

    try {

        auto conexion = conectar();

        Registro::info(
            "Conexion exitosa con PostgreSQL"
        );

        return true;

    } catch (const std::exception& error) {

        Registro::error(
            "Error de conexion:",
            error.what()
        );

        return false;
    }
}

json BaseDatos::campoAJson(
    bool esNulo,
    pqxx::oid tipo,
    std::string_view valor
) {

    if (esNulo) {
        return nullptr;
    }

    switch (tipo) {

        case BOOL:
            return valor == "t";

        case INT2:
        case INT4:
        case INT8:
        case OID:
            return std::stoll(std::string(valor));

        case FLOAT4:
        case FLOAT8:
        case NUMERIC:
            return std::stod(std::string(valor));

        case JSON:
        case JSONB:
            return json::parse(valor);

        default:
            return std::string(valor);
    }
}

json BaseDatos::resultadoAJson(
    const pqxx::result& resultado
) {

    json lista = json::array();

    for (const auto& fila : resultado) {

        lista.push_back(filaAJson(fila));
    }

    return lista;
}
