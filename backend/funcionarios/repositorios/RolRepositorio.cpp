
#include "repositorios/RolRepositorio.h"

#include <algorithm>
#include <iterator>

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"

using nlohmann::json;

namespace {

// La version cambia cuando cambian los permisos del rol.
const std::string VERSION_PERMISOS = R"SQL(
    md5(
        COALESCE(
            string_agg(
                p.codigo, ','
                ORDER BY p.codigo COLLATE "C"
            ),
            ''
        )
    )
)SQL";

const std::string FROM_PERMISOS_ROL = R"SQL(
    FROM academia.rol r

    LEFT JOIN academia.rol_permiso rp
        ON rp.id_rol = r.id_rol

    LEFT JOIN academia.permiso p
        ON p.id_permiso = rp.id_permiso
)SQL";

void registrarCambio(
    pqxx::work& transaccion,
    const CambioPermisosRol& cambio,
    const std::string& codigo,
    const std::string& accion
) {

    transaccion.exec(R"SQL(
        INSERT INTO academia.auditoria_rol_permiso (
            id_usuario,
            nombre_usuario,
            id_rol,
            codigo_permiso,
            accion
        )
        VALUES ($1, $2, $3, $4, $5)
    )SQL", pqxx::params{
        cambio.idUsuario,
        cambio.nombreUsuario,
        cambio.idRol,
        codigo,
        accion
    });
}

} // namespace

// Obtener la matriz de roles y permisos desde PostgreSQL.
json RolRepositorio::matrizRolesPermisos() const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    // Consultar los permisos registrados.
    json permisos = BaseDatos::resultadoAJson(
        transaccion.exec(R"SQL(

            SELECT

                codigo AS clave,

                nombre AS descripcion,

                SPLIT_PART(
                    codigo,
                    ':',
                    1
                ) AS modulo

            FROM academia.permiso

            ORDER BY id_permiso

        )SQL")
    );

    // Consultar los roles y sus permisos asociados.
    json roles = BaseDatos::resultadoAJson(
        transaccion.exec(R"SQL(

            SELECT

                r.id_rol,

                r.nombre AS rol,

                COALESCE(

                    json_agg(
                        p.codigo
                        ORDER BY p.codigo
                    ) FILTER (
                        WHERE p.codigo IS NOT NULL
                    ),

                    '[]'::json

                ) AS permisos

            FROM academia.rol r

            LEFT JOIN academia.rol_permiso rp
                ON rp.id_rol = r.id_rol

            LEFT JOIN academia.permiso p
                ON p.id_permiso = rp.id_permiso

            GROUP BY
                r.id_rol,
                r.nombre

            ORDER BY r.id_rol

        )SQL")
    );

    // Normalizar los nombres de los roles.
    for (auto& fila : roles) {

        auto canonico = CatalogoPermisos::rolCanonico(
            fila["rol"].get<std::string>()
        );

        if (canonico) {

            fila["rol"] = *canonico;
        }
    }

    transaccion.commit();

    return {
        {"permisos", permisos},
        {"roles", roles}
    };
}

// Obtener la version de los permisos de cada rol.
json RolRepositorio::versionesPermisos() const {

    auto conexion = db_.conectar();

    pqxx::read_transaction transaccion(conexion);

    json versiones = json::object();

    for (const auto& fila : transaccion.exec(
            "SELECT r.id_rol, " + VERSION_PERMISOS +
            " AS version " + FROM_PERMISOS_ROL +
            " GROUP BY r.id_rol"
        )) {

        versiones[BaseDatos::texto(fila["id_rol"])] =
            BaseDatos::texto(fila["version"]);
    }

    return versiones;
}

// Reemplazar los permisos de un rol en una sola transaccion.
json RolRepositorio::reemplazarPermisos(
    const CambioPermisosRol& cambio,
    const ValidadorCambio& validar
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    // Serializar las ediciones simultaneas de la matriz.
    transaccion.exec(
        "SELECT pg_advisory_xact_lock(8142026, 5)"
    );

    auto filas = transaccion.exec(
        "SELECT r.nombre, " + VERSION_PERMISOS +
        " AS version " + FROM_PERMISOS_ROL +
        " WHERE r.id_rol = $1 GROUP BY r.id_rol, r.nombre",
        pqxx::params{cambio.idRol}
    );

    if (filas.empty()) {
        throw NoEncontrado("El rol indicado no existe.");
    }

    if (BaseDatos::texto(filas[0]["version"]) != cambio.version) {

        throw Conflicto(
            "Los permisos del rol fueron modificados por otro "
            "usuario. Actualiza la pagina e intentalo nuevamente."
        );
    }

    const std::string nombre =
        BaseDatos::texto(filas[0]["nombre"]);

    const std::string rol =
        CatalogoPermisos::rolCanonico(nombre).value_or(nombre);

    // Todos los permisos registrados y los del rol.
    std::set<std::string> registrados;
    std::set<std::string> actuales;

    for (const auto& fila : transaccion.exec(R"SQL(
            SELECT
                p.codigo,
                EXISTS (
                    SELECT 1
                    FROM academia.rol_permiso rp
                    WHERE rp.id_permiso = p.id_permiso
                      AND rp.id_rol = $1
                ) AS asignado
            FROM academia.permiso p
        )SQL", pqxx::params{cambio.idRol})) {

        const std::string codigo =
            BaseDatos::texto(fila["codigo"]);

        registrados.insert(codigo);

        if (fila["asignado"].as<bool>()) {
            actuales.insert(codigo);
        }
    }

    for (const auto& codigo : cambio.permisos) {

        if (registrados.count(codigo) == 0) {

            throw DatosInvalidos(
                "El permiso " + codigo + " no existe."
            );
        }
    }

    std::vector<std::string> agregados;
    std::vector<std::string> quitados;

    std::set_difference(
        cambio.permisos.begin(), cambio.permisos.end(),
        actuales.begin(), actuales.end(),
        std::back_inserter(agregados)
    );

    std::set_difference(
        actuales.begin(), actuales.end(),
        cambio.permisos.begin(), cambio.permisos.end(),
        std::back_inserter(quitados)
    );

    validar(rol, agregados, quitados);

    for (const auto& codigo : quitados) {

        transaccion.exec(R"SQL(
            DELETE FROM academia.rol_permiso rp
            USING academia.permiso p
            WHERE p.id_permiso = rp.id_permiso
              AND rp.id_rol = $1
              AND p.codigo = $2
        )SQL", pqxx::params{cambio.idRol, codigo});

        registrarCambio(
            transaccion, cambio, codigo, "Quitado"
        );
    }

    for (const auto& codigo : agregados) {

        transaccion.exec(R"SQL(
            INSERT INTO academia.rol_permiso (id_rol, id_permiso)
            SELECT $1, p.id_permiso
            FROM academia.permiso p
            WHERE p.codigo = $2
        )SQL", pqxx::params{cambio.idRol, codigo});

        registrarCambio(
            transaccion, cambio, codigo, "Agregado"
        );
    }

    const std::string version = transaccion.exec(
        "SELECT " + VERSION_PERMISOS + FROM_PERMISOS_ROL +
        " WHERE r.id_rol = $1",
        pqxx::params{cambio.idRol}
    ).one_row()[0].as<std::string>();

    transaccion.commit();

    return {
        {"id_rol", cambio.idRol},
        {"rol", rol},
        {"permisos", cambio.permisos},
        {"version", version},
        {"agregados", agregados},
        {"quitados", quitados}
    };
}
