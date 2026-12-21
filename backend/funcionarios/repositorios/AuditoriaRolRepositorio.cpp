#include "repositorios/AuditoriaRolRepositorio.h"

#include "dominio/Permisos.h"

using nlohmann::json;

namespace {

// $1 rol, $2 accion, $3 permiso, $4 usuario, $5 desde, $6 hasta.
// Las fechas se comparan en la zona horaria de la sesion.
const std::string CONDICIONES = R"SQL(
    WHERE ($1::int IS NULL OR a.id_rol = $1::int)
      AND ($2::varchar IS NULL OR a.accion = $2::varchar)
      AND ($3::varchar IS NULL OR a.codigo_permiso = $3::varchar)
      AND (
          $4::varchar IS NULL
          OR a.nombre_usuario ILIKE
             '%' || replace(replace(replace($4::varchar,
                 '\', '\\'), '%', '\%'), '_', '\_') || '%'
      )
      AND ($5::date IS NULL OR a.fecha >= $5::date)
      AND ($6::date IS NULL OR a.fecha < $6::date + 1)
)SQL";

} // namespace

json AuditoriaRolRepositorio::consultar(const FiltroAuditoriaRol& filtro) const {

    auto conexion = db_.conectar();

    pqxx::read_transaction transaccion(conexion);

    json respuesta = {
        {"disponible", false},
        {"total", 0},
        {"limite", filtro.limite},
        {"desplazamiento", filtro.desplazamiento},
        {"registros", json::array()}
    };

    const bool existe = transaccion.exec(
        "SELECT to_regclass('academia.auditoria_rol_permiso') IS NOT NULL"
    ).one_row()[0].as<bool>();

    if (!existe) {
        transaccion.commit();
        return respuesta;
    }

    const int total = transaccion.exec(
        "SELECT COUNT(*)::int FROM academia.auditoria_rol_permiso a " + CONDICIONES,
        pqxx::params{
            filtro.idRol, filtro.accion, filtro.permiso,
            filtro.usuario, filtro.desde, filtro.hasta
        }
    ).one_row()[0].as<int>();

    const pqxx::params pagina{
        filtro.idRol, filtro.accion, filtro.permiso,
        filtro.usuario, filtro.desde, filtro.hasta,
        filtro.limite, filtro.desplazamiento
    };

    json registros = BaseDatos::resultadoAJson(transaccion.exec(R"SQL(
        SELECT
            a.id_auditoria,
            to_char(a.fecha AT TIME ZONE 'UTC',
                    'YYYY-MM-DD"T"HH24:MI:SS"Z"') AS fecha,
            a.nombre_usuario,
            (a.id_usuario IS NULL) AS cuenta_eliminada,
            a.id_rol,
            r.nombre AS rol,
            a.codigo_permiso,
            p.nombre AS nombre_permiso,
            a.accion
        FROM academia.auditoria_rol_permiso a
        JOIN academia.rol r
            ON r.id_rol = a.id_rol
        LEFT JOIN academia.permiso p
            ON p.codigo = a.codigo_permiso
    )SQL" + CONDICIONES + R"SQL(
        ORDER BY a.fecha DESC, a.id_auditoria DESC
        LIMIT $7 OFFSET $8
    )SQL", pagina));

    // Mismo nombre de rol que muestra la matriz de permisos.
    for (auto& fila : registros) {

        auto canonico = CatalogoPermisos::rolCanonico(fila["rol"].get<std::string>());

        if (canonico) {
            fila["rol"] = *canonico;
        }
    }

    transaccion.commit();

    respuesta["disponible"] = true;
    respuesta["total"] = total;
    respuesta["registros"] = std::move(registros);

    return respuesta;
}
