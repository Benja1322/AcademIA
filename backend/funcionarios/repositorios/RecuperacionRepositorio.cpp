#include "repositorios/RecuperacionRepositorio.h"

#include "dominio/Excepciones.h"
#include "modelos/Entidad.h"

std::string RecuperacionRepositorio::condicionVigente(const std::string& alias) {
    std::string prefijo = alias.empty() ? "" : alias + ".";
    return prefijo + "fecha_uso IS NULL AND " + prefijo + "fecha_expiracion > CURRENT_TIMESTAMP";
}

bool RecuperacionRepositorio::solicitudReciente(const std::string& idUsuario, int segundos) const {
    auto conexion = db_.conectar();
    pqxx::work transaccion(conexion);
    return transaccion
        .exec(R"SQL(
        SELECT EXISTS (
            SELECT 1 FROM recuperacion_contrasena
            WHERE id_usuario = $1
              AND fecha_creacion > CURRENT_TIMESTAMP - make_interval(secs => $2)
        )
    )SQL",
              pqxx::params{idUsuario, segundos})
        .one_row()[0]
        .as<bool>();
}

void RecuperacionRepositorio::crear(const std::string& idUsuario, const std::string& tokenHash,
                                    int minutosVigencia) const {
    auto conexion = db_.conectar();
    pqxx::work transaccion(conexion);
    transaccion.exec("UPDATE recuperacion_contrasena SET fecha_uso = CURRENT_TIMESTAMP WHERE id_usuario = $1 AND " +
                         condicionVigente(),
                     pqxx::params{idUsuario});
    transaccion.exec(R"SQL(
        INSERT INTO recuperacion_contrasena (id_usuario, token_hash, fecha_expiracion)
        VALUES ($1, $2, CURRENT_TIMESTAMP + make_interval(mins => $3))
    )SQL",
                     pqxx::params{idUsuario, tokenHash, minutosVigencia});
    transaccion.commit();
}

bool RecuperacionRepositorio::esVigente(const std::string& tokenHash) const {
    auto conexion = db_.conectar();
    pqxx::work transaccion(conexion);
    return transaccion
        .exec(R"SQL(
        SELECT EXISTS (
            SELECT 1 FROM recuperacion_contrasena r
            JOIN usuario u ON u.id_usuario = r.id_usuario
            WHERE r.token_hash = $1 AND )SQL" +
                  condicionVigente("r") + R"SQL(
              AND COALESCE(u.estado, 'Activo') = 'Activo'
        )
    )SQL",
              pqxx::params{tokenHash})
        .one_row()[0]
        .as<bool>();
}

void RecuperacionRepositorio::consumir(const std::string& tokenHash, const std::string& contrasenaEncriptada) const {
    auto conexion = db_.conectar();
    pqxx::work transaccion(conexion);
    // FOR UPDATE: si llegan dos peticiones con el mismo token, solo una lo usa.
    auto resultado = transaccion.exec(R"SQL(
        SELECT r.id_usuario, COALESCE(u.estado, 'Activo') AS estado
        FROM recuperacion_contrasena r
        JOIN usuario u ON u.id_usuario = r.id_usuario
        WHERE r.token_hash = $1 AND )SQL" + condicionVigente("r") +
                                          " FOR UPDATE OF r",
                                      pqxx::params{tokenHash});
    if (resultado.empty()) throw EnlaceInvalido();
    std::string idUsuario = BaseDatos::texto(resultado[0]["id_usuario"]);
    if (BaseDatos::texto(resultado[0]["estado"]) != ACTIVO) throw CuentaInhabilitada();

    transaccion.exec(R"SQL(
        UPDATE usuario
        SET contrasena = $1,
            debe_cambiar_contrasena = FALSE
        WHERE id_usuario = $2
    )SQL",
                     pqxx::params{contrasenaEncriptada, idUsuario});
    // Se anula este token y cualquier otro pendiente del mismo usuario.
    transaccion.exec("UPDATE recuperacion_contrasena SET fecha_uso = CURRENT_TIMESTAMP WHERE id_usuario = $1 AND " +
                         condicionVigente(),
                     pqxx::params{idUsuario});
    transaccion.commit();
}
