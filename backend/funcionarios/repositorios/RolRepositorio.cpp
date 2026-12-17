
#include "repositorios/RolRepositorio.h"

#include "dominio/Permisos.h"

using nlohmann::json;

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
