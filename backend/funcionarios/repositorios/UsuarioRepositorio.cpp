
#include "repositorios/UsuarioRepositorio.h"

#include <map>

#include "dominio/Permisos.h"
#include "modelos/EstudianteCuenta.h"
#include "modelos/Funcionario.h"
#include "util/Registro.h"
#include "util/Texto.h"
#include "util/GeneradorNombreUsuario.h"

using nlohmann::json;

namespace {

using BD = BaseDatos;

// Consultar la cuenta y los datos de su titular.
const std::string SELECT_USUARIO = R"SQL(
    SELECT
        u.id_usuario,
        u.nombre_usuario,
        u.contrasena,

        COALESCE(
            f.correo_institucional,
            e.correo_institucional
        ) AS correo_institucional,

        CASE
            WHEN u.estado THEN 'Activo'
            ELSE 'Inactivo'
        END AS estado,

        FALSE AS debe_cambiar_contrasena,
        NULL::text AS motivo_inhabilitacion,

        CASE
            WHEN f.rut IS NOT NULL THEN 'funcionario'
            WHEN e.rut IS NOT NULL THEN 'estudiante'
        END AS tipo_titular,

        COALESCE(f.rut, e.rut) AS titular_rut,
        COALESCE(f.nombres, e.nombres) AS titular_nombres,

        COALESCE(
            f.apellido_paterno,
            e.apellido_paterno
        ) AS titular_apellido_paterno,

        COALESCE(
            f.apellido_materno,
            e.apellido_materno
        ) AS titular_apellido_materno,

        e.fecha_nacimiento AS titular_fecha_nacimiento,

        COALESCE(
            f.correo_institucional,
            e.correo_institucional
        ) AS titular_correo_institucional,

        NULL::text AS titular_correo_personal,
        e.telefono AS titular_telefono,

        CASE
            WHEN COALESCE(f.estado, e.estado)
                THEN 'Activo'
            ELSE 'Inactivo'
        END AS titular_estado,

        NULL::date AS titular_fecha_ingreso
)SQL";

const std::string FROM_USUARIO = R"SQL(
    FROM academia.usuario u

    LEFT JOIN academia.funcionario f
        ON f.rut = u.rut_funcionario

    LEFT JOIN academia.estudiante e
        ON e.rut = u.rut_estudiante
)SQL";

// Serializar las modificaciones administrativas
// realizadas mediante este repositorio.
void bloquearAdministracion(pqxx::work& transaccion) {

    transaccion.exec(
        "SELECT pg_advisory_xact_lock(8142026, 4)"
    );
}

// Comprobar si existe un administrador activo.
bool existeAdminActivo(pqxx::work& transaccion) {

    return transaccion.exec(R"SQL(
        SELECT EXISTS (
            SELECT 1
            FROM academia.usuario u

            INNER JOIN academia.usuario_rol ur
                ON ur.id_usuario = u.id_usuario

            INNER JOIN academia.funcionario f
                ON f.rut = u.rut_funcionario

            WHERE ur.id_rol = 4
              AND u.estado = TRUE
              AND f.estado = TRUE
        )
    )SQL").one_row()[0].as<bool>();
}

// Impedir que una operacion elimine al ultimo
// administrador activo.
void protegerAdministrador(
    pqxx::work& transaccion,
    bool habiaAdministrador
) {

    if (
        habiaAdministrador &&
        !existeAdminActivo(transaccion)
    ) {
        throw Conflicto(
            "Debe permanecer al menos un administrador activo."
        );
    }
}

// Revocar los tokens de recuperacion pendientes.
void revocarRecuperaciones(
    pqxx::work& transaccion,
    const std::string& idUsuario
) {

    transaccion.exec(R"SQL(
        UPDATE academia.recuperacion_contrasena

        SET fecha_revocacion = clock_timestamp()

        WHERE id_usuario = $1
          AND fecha_utilizacion IS NULL
          AND fecha_revocacion IS NULL
    )SQL", pqxx::params{idUsuario});
}

} // namespace


// ======================================================
// CONSTRUCCION DE OBJETOS
// ======================================================

std::shared_ptr<Persona>
UsuarioRepositorio::titularDesdeFila(
    const pqxx::row_ref& fila
) {

    auto tipo = BD::textoOpcional(
        fila["tipo_titular"]
    );

    if (!tipo) {
        return nullptr;
    }

    Persona::Datos datos{

        .rut = BD::texto(
            fila["titular_rut"]
        ),

        .idUsuario = BD::texto(
            fila["id_usuario"]
        ),

        .nombres = BD::texto(
            fila["titular_nombres"]
        ),

        .apellidoPaterno = BD::texto(
            fila["titular_apellido_paterno"]
        ),

        .apellidoMaterno = BD::textoOpcional(
            fila["titular_apellido_materno"]
        ),

        .fechaNacimiento = BD::textoOpcional(
            fila["titular_fecha_nacimiento"]
        ),

        .correoInstitucional = BD::textoOpcional(
            fila["titular_correo_institucional"]
        ),

        .correoPersonal = BD::textoOpcional(
            fila["titular_correo_personal"]
        ),

        .telefono = BD::textoOpcional(
            fila["titular_telefono"]
        ),

        .estado = BD::texto(
            fila["titular_estado"]
        )
    };

    return Persona::crearDeTipo(
        *tipo,
        std::move(datos),
        BD::textoOpcional(
            fila["titular_fecha_ingreso"]
        )
    );
}


Usuario UsuarioRepositorio::usuarioDesdeFila(
    const pqxx::row_ref& fila
) {

    Usuario usuario(
        Usuario::Cuenta{

            .idUsuario = BD::texto(
                fila["id_usuario"]
            ),

            .nombreUsuario = BD::texto(
                fila["nombre_usuario"]
            ),

            .contrasena = BD::texto(
                fila["contrasena"]
            ),

            .correoInstitucional = BD::texto(
                fila["correo_institucional"]
            ),

            .estado = BD::texto(
                fila["estado"]
            ),

            .debeCambiarContrasena = false,

            .motivoInhabilitacion = std::nullopt
        }
    );

    usuario.asignarTitular(
        titularDesdeFila(fila)
    );

    return usuario;
}


// ======================================================
// ROLES Y PERMISOS
// ======================================================

void UsuarioRepositorio::cargarRoles(
    pqxx::work& transaccion,
    Usuario& usuario
) {

    auto resultado = transaccion.exec(R"SQL(

        SELECT
            r.id_rol,
            r.nombre,

            p.id_permiso,
            p.codigo,
            p.nombre AS nombre_permiso,

            SPLIT_PART(
                p.codigo,
                ':',
                1
            ) AS modulo

        FROM academia.usuario_rol ur

        INNER JOIN academia.rol r
            ON r.id_rol = ur.id_rol

        LEFT JOIN academia.rol_permiso rp
            ON rp.id_rol = r.id_rol

        LEFT JOIN academia.permiso p
            ON p.id_permiso = rp.id_permiso

        WHERE ur.id_usuario = $1

        ORDER BY r.id_rol, p.codigo

    )SQL", pqxx::params{
        usuario.idUsuario()
    });

    std::vector<int> orden;
    std::map<int, Rol> roles;

    for (const auto& fila : resultado) {

        int idRol = fila["id_rol"].as<int>();

        auto it = roles.find(idRol);

        if (it == roles.end()) {

            it = roles.emplace(
                idRol,
                Rol(
                    idRol,
                    BD::texto(fila["nombre"]),
                    "Activo"
                )
            ).first;

            orden.push_back(idRol);
        }

        if (!fila["id_permiso"].is_null()) {

            it->second.agregarPermiso(
                Permiso(
                    fila["id_permiso"].as<int>(),
                    BD::texto(fila["codigo"]),
                    BD::texto(fila["nombre_permiso"]),
                    BD::texto(fila["modulo"]),
                    "Activo"
                )
            );
        }
    }

    for (int idRol : orden) {

        usuario.agregarRol(
            roles.at(idRol)
        );
    }
}


// ======================================================
// BUSQUEDA DE USUARIOS
// ======================================================

std::optional<Usuario> UsuarioRepositorio::buscar(
    const std::string& condicion,
    const std::string& valor
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    auto resultado = transaccion.exec(
        SELECT_USUARIO +
        FROM_USUARIO +
        " WHERE " + condicion +
        " LIMIT 2",
        pqxx::params{valor}
    );

    // No devolver una cuenta si existe ambiguedad.
    if (resultado.size() != 1) {
        return std::nullopt;
    }

    Usuario usuario = usuarioDesdeFila(
        resultado[0]
    );

    cargarRoles(
        transaccion,
        usuario
    );

    transaccion.commit();

    return usuario;
}


std::optional<Usuario>
UsuarioRepositorio::buscarPorId(
    const std::string& idUsuario
) const {

    return buscar(
        "u.id_usuario::text = $1",
        idUsuario
    );
}


std::optional<Usuario>
UsuarioRepositorio::buscarPorCorreoInstitucional(
    const std::string& correo
) const {

    return buscar(
        R"SQL(
            LOWER(
                COALESCE(
                    f.correo_institucional,
                    e.correo_institucional
                )
            ) = LOWER($1)
        )SQL",
        Texto::recortar(correo)
    );
}


std::optional<Usuario>
UsuarioRepositorio::buscarPorNombreUsuario(
    const std::string& nombreUsuario
) const {

    return buscar(
        "LOWER(u.nombre_usuario) = LOWER($1)",
        Texto::recortar(nombreUsuario)
    );
}


std::optional<Usuario>
UsuarioRepositorio::buscarPorCredencial(
    const std::string& identificador
) const {

    std::string limpio = Texto::recortar(
        identificador
    );

    if (limpio.empty()) {
        return std::nullopt;
    }

    // El inicio de sesion utiliza exclusivamente
    // el nombre de usuario.
    return buscarPorNombreUsuario(limpio);
}


// ======================================================
// LISTADO DE USUARIOS
// ======================================================

std::vector<Usuario>
UsuarioRepositorio::listar() const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    auto resultado = transaccion.exec(

        SELECT_USUARIO +

        ", r.id_rol, r.nombre AS rol_nombre " +

        FROM_USUARIO +

        R"SQL(

            LEFT JOIN academia.usuario_rol ur
                ON u.id_usuario = ur.id_usuario

            LEFT JOIN academia.rol r
                ON ur.id_rol = r.id_rol

            ORDER BY
                titular_apellido_paterno,
                titular_nombres,
                u.id_usuario,
                r.id_rol

        )SQL"
    );

    std::vector<Usuario> usuarios;

    std::map<std::string, std::size_t> posicion;

    for (const auto& fila : resultado) {

        std::string id = BD::texto(
            fila["id_usuario"]
        );

        auto it = posicion.find(id);

        if (it == posicion.end()) {

            it = posicion.emplace(
                id,
                usuarios.size()
            ).first;

            usuarios.push_back(
                usuarioDesdeFila(fila)
            );
        }

        if (!fila["id_rol"].is_null()) {

            usuarios[it->second].agregarRol(
                Rol(
                    fila["id_rol"].as<int>(),
                    BD::texto(fila["rol_nombre"]),
                    "Activo"
                )
            );
        }
    }

    transaccion.commit();

    return usuarios;
}


// ======================================================
// ESTADISTICAS
// ======================================================

json UsuarioRepositorio::resumenUsuarios() const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    json totales = BD::filaAJson(
        transaccion.exec(R"SQL(

            SELECT

                COUNT(*) AS total,

                COUNT(*) FILTER (
                    WHERE u.estado = TRUE
                ) AS activos,

                COUNT(*) FILTER (
                    WHERE u.estado = FALSE
                ) AS inactivos,

                COUNT(*) FILTER (
                    WHERE NOT EXISTS (
                        SELECT 1
                        FROM academia.usuario_rol ur
                        WHERE ur.id_usuario = u.id_usuario
                    )
                ) AS sin_rol

            FROM academia.usuario u

        )SQL").one_row()
    );

    json porRol = BD::resultadoAJson(
        transaccion.exec(R"SQL(

            SELECT

                r.nombre AS rol,

                COUNT(u.id_usuario) AS total,

                COUNT(u.id_usuario) FILTER (
                    WHERE u.estado = TRUE
                ) AS activos

            FROM academia.rol r

            LEFT JOIN academia.usuario_rol ur
                ON ur.id_rol = r.id_rol

            LEFT JOIN academia.usuario u
                ON u.id_usuario = ur.id_usuario

            GROUP BY
                r.id_rol,
                r.nombre

            ORDER BY r.id_rol

        )SQL")
    );

    json personas = BD::filaAJson(
        transaccion.exec(R"SQL(

            SELECT

                (
                    SELECT COUNT(*)
                    FROM academia.funcionario
                ) AS funcionarios,

                (
                    SELECT COUNT(*)
                    FROM academia.estudiante
                ) AS estudiantes

        )SQL").one_row()
    );

    totales["por_rol"] = porRol;

    totales.update(personas);

    transaccion.commit();

    return totales;
}


long long UsuarioRepositorio::contarAdminsActivos(
    const std::optional<std::string>& excluirId
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    auto resultado = transaccion.exec(R"SQL(

        SELECT COUNT(DISTINCT u.id_usuario)

        FROM academia.usuario u

        INNER JOIN academia.usuario_rol ur
            ON ur.id_usuario = u.id_usuario

        INNER JOIN academia.funcionario f
            ON f.rut = u.rut_funcionario

        WHERE ur.id_rol = 4

          AND u.estado = TRUE

          AND f.estado = TRUE

          AND (
              $1::text IS NULL
              OR u.id_usuario::text <> $1::text
          )

    )SQL", pqxx::params{excluirId});

    return resultado.one_row()[0].as<long long>();
}


// ======================================================
// MANEJO DE DUPLICADOS
// ======================================================

UsuarioDuplicado UsuarioRepositorio::duplicado(
    const pqxx::unique_violation& error
) {

    std::string mensaje = Texto::minusculas(
        error.what()
    );

    if (Texto::contiene(mensaje, "correo")) {

        return UsuarioDuplicado(
            UsuarioDuplicado::Campo::Correo
        );
    }

    if (Texto::contiene(mensaje, "nombre_usuario")) {

        return UsuarioDuplicado(
            UsuarioDuplicado::Campo::NombreUsuario
        );
    }

    return UsuarioDuplicado(
        UsuarioDuplicado::Campo::NombreUsuario
    );
}


// ======================================================
// ASIGNACION DE ROLES
// ======================================================

void UsuarioRepositorio::insertarRoles(
    pqxx::work& transaccion,
    const Usuario& usuario
) {

    if (usuario.roles().empty()) {

        throw DatosInvalidos(
            "El usuario debe tener al menos un rol."
        );
    }

    for (const auto& rol : usuario.roles()) {

        if (!rol.idRol()) {

            throw DatosInvalidos(
                "Identificador de rol invalido."
            );
        }

        transaccion.exec(R"SQL(

            INSERT INTO academia.usuario_rol (
                id_usuario,
                id_rol
            )

            VALUES ($1, $2)

            ON CONFLICT (
                id_usuario,
                id_rol
            ) DO NOTHING

        )SQL", pqxx::params{
            usuario.idUsuario(),
            *rol.idRol()
        });
    }
}


// ======================================================
// CREACION DE USUARIOS
// ======================================================

bool UsuarioRepositorio::nombreUsuarioDisponible(
    pqxx::work& transaccion,
    const std::string& nombreUsuario
) {
    return transaccion.exec(R"SQL(
        SELECT NOT EXISTS (
            SELECT 1 FROM academia.usuario
            WHERE LOWER(nombre_usuario) = LOWER($1)
        )
    )SQL", pqxx::params{nombreUsuario}).one_row()[0].as<bool>();
}

std::string UsuarioRepositorio::generarNombreUsuario(
    pqxx::work& transaccion,
    const Persona& titular
) {
    auto candidatos = GeneradorNombreUsuario::generarCandidatos(
        titular.nombres(), titular.apellidoPaterno(),
        titular.apellidoMaterno().value_or("")
    );
    for (const auto& candidato : candidatos) {
        if (nombreUsuarioDisponible(transaccion, candidato)) {
            return candidato;
        }
    }
    for (std::size_t numero = 2; numero <= 1000000; ++numero) {
        auto candidato = GeneradorNombreUsuario::generarConNumero(candidatos.back(), numero);
        if (nombreUsuarioDisponible(transaccion, candidato)) {
            return candidato;
        }
    }
    throw Conflicto("No se pudo generar un nombre de usuario disponible.");
}

UsuarioRepositorio::CuentaCreada UsuarioRepositorio::crear(
    const Usuario& usuario
) const {

    if (!usuario.titular()) {

        throw DatosInvalidos(
            "La cuenta debe tener un titular."
        );
    }

    if (usuario.roles().empty()) {

        throw DatosInvalidos(
            "Debe asignar al menos un rol."
        );
    }

    if (
        usuario.contrasena().rfind(
            "$argon2id$",
            0
        ) != 0
    ) {

        throw DatosInvalidos(
            "La contrasena debe estar protegida con Argon2id."
        );
    }

    try {

        auto conexion = db_.conectar();

        pqxx::work transaccion(conexion);

        bloquearAdministracion(transaccion);

        std::optional<std::string> rutEstudiante;
        std::optional<std::string> rutFuncionario;

        const auto& titular = usuario.titular();

        if (
            titular->tipo() == EstudianteCuenta::TIPO
        ) {

            rutEstudiante = titular->rut();

        } else if (
            titular->tipo() == Funcionario::TIPO
        ) {

            rutFuncionario = titular->rut();

        } else {

            throw DatosInvalidos(
                "Tipo de titular invalido."
            );
        }

        // Leer los datos del titular existente, no los enviados por el cliente.
        auto datos = transaccion.exec(
            rutEstudiante ?
                "SELECT nombres, apellido_paterno, apellido_materno FROM academia.estudiante WHERE rut = $1 FOR SHARE" :
                "SELECT nombres, apellido_paterno, apellido_materno FROM academia.funcionario WHERE rut = $1 FOR SHARE",
            pqxx::params{titular->rut()}
        );
        if (datos.empty()) {
            throw DatosInvalidos("El titular no existe.");
        }
        Persona::Datos datosTitular{};
        datosTitular.rut = titular->rut();
        datosTitular.nombres = BD::texto(datos[0]["nombres"]);
        datosTitular.apellidoPaterno = BD::texto(datos[0]["apellido_paterno"]);
        datosTitular.apellidoMaterno = BD::textoOpcional(datos[0]["apellido_materno"]);
        auto titularReal = Persona::crearDeTipo(titular->tipo(), std::move(datosTitular));
        if (!titularReal) {
            throw DatosInvalidos("Tipo de titular invalido.");
        }
        const std::string nombreGenerado = generarNombreUsuario(transaccion, *titularReal);

        // PostgreSQL genera el identificador.
        auto resultado = transaccion.exec(R"SQL(

            INSERT INTO academia.usuario (

                nombre_usuario,
                contrasena,
                estado,
                rut_estudiante,
                rut_funcionario

            )

            VALUES ($1, $2, $3, $4, $5)

            RETURNING id_usuario

        )SQL", pqxx::params{

            nombreGenerado,

            usuario.contrasena(),

            usuario.estado() == "Activo",

            rutEstudiante,

            rutFuncionario
        });

        int idUsuario = resultado.one_row()[0].as<int>();

        // Asignar roles utilizando el ID generado.
        for (const auto& rol : usuario.roles()) {

            if (!rol.idRol()) {

                throw DatosInvalidos(
                    "Identificador de rol invalido."
                );
            }

            transaccion.exec(R"SQL(

                INSERT INTO academia.usuario_rol (
                    id_usuario,
                    id_rol
                )

                VALUES ($1, $2)

                ON CONFLICT (
                    id_usuario,
                    id_rol
                ) DO NOTHING

            )SQL", pqxx::params{
                idUsuario,
                *rol.idRol()
            });
        }

        transaccion.commit();
        return {std::to_string(idUsuario), nombreGenerado};

    } catch (const pqxx::unique_violation& error) {

        throw duplicado(error);

    } catch (const pqxx::foreign_key_violation&) {

        throw DatosInvalidos(
            "El titular o alguno de los roles no existe."
        );
    }
}


// ======================================================
// ACTUALIZACION DE USUARIOS
// ======================================================

void UsuarioRepositorio::actualizar(
    const Usuario& usuario
) const {

    try {

        auto conexion = db_.conectar();

        pqxx::work transaccion(conexion);

        bloquearAdministracion(transaccion);

        bool habiaAdministrador =
            existeAdminActivo(transaccion);

        auto cuenta = transaccion.exec(R"SQL(

            SELECT id_usuario

            FROM academia.usuario

            WHERE id_usuario::text = $1

            FOR UPDATE

        )SQL", pqxx::params{
            usuario.idUsuario()
        });

        if (cuenta.empty()) {

            throw NoEncontrado(
                "Usuario no encontrado."
            );
        }

        transaccion.exec(R"SQL(

            UPDATE academia.usuario

            SET nombre_usuario = $1

            WHERE id_usuario = $2

        )SQL", pqxx::params{

            usuario.nombreUsuario(),

            usuario.idUsuario()
        });

        // No modificar los datos personales del titular.

        transaccion.exec(R"SQL(

            DELETE FROM academia.usuario_rol

            WHERE id_usuario = $1

        )SQL", pqxx::params{
            usuario.idUsuario()
        });

        insertarRoles(
            transaccion,
            usuario
        );

        protegerAdministrador(
            transaccion,
            habiaAdministrador
        );

        transaccion.commit();

    } catch (const pqxx::unique_violation& error) {

        throw duplicado(error);
    }
}


// ======================================================
// ESTADO DE LA CUENTA
// ======================================================

bool UsuarioRepositorio::guardarEstado(
    const Usuario& usuario
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    bloquearAdministracion(transaccion);

    bool habiaAdministrador =
        existeAdminActivo(transaccion);

    if (
        usuario.estado() != "Activo" &&
        usuario.estado() != "Inactivo"
    ) {

        throw DatosInvalidos(
            "Estado de usuario invalido."
        );
    }

    bool activo = usuario.estado() == "Activo";

    auto resultado = transaccion.exec(R"SQL(

        UPDATE academia.usuario

        SET estado = $1

        WHERE id_usuario::text = $2

    )SQL", pqxx::params{

        activo,

        usuario.idUsuario()
    });

    if (resultado.affected_rows() == 0) {

        return false;
    }

    if (!activo) {

        revocarRecuperaciones(
            transaccion,
            usuario.idUsuario()
        );
    }

    protegerAdministrador(
        transaccion,
        habiaAdministrador
    );

    transaccion.commit();

    return true;
}


// ======================================================
// CAMBIO DE CONTRASENA
// ======================================================

bool UsuarioRepositorio::guardarContrasena(
    const Usuario& usuario
) const {

    if (
        usuario.contrasena().rfind(
            "$argon2id$",
            0
        ) != 0
    ) {

        throw DatosInvalidos(
            "Hash de contrasena invalido."
        );
    }

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    auto resultado = transaccion.exec(R"SQL(

        UPDATE academia.usuario

        SET contrasena = $1

        WHERE id_usuario::text = $2

    )SQL", pqxx::params{

        usuario.contrasena(),

        usuario.idUsuario()
    });

    if (resultado.affected_rows() == 0) {

        return false;
    }

    revocarRecuperaciones(
        transaccion,
        usuario.idUsuario()
    );

    transaccion.commit();

    return true;
}


// ======================================================
// ELIMINACION DE USUARIOS
// ======================================================

bool UsuarioRepositorio::eliminar(
    const std::string& idUsuario
) const {

    try {

        auto conexion = db_.conectar();

        pqxx::work transaccion(conexion);

        bloquearAdministracion(transaccion);

        bool habiaAdministrador =
            existeAdminActivo(transaccion);

        auto cuenta = transaccion.exec(R"SQL(

            SELECT id_usuario

            FROM academia.usuario

            WHERE id_usuario::text = $1

            FOR UPDATE

        )SQL", pqxx::params{idUsuario});

        if (cuenta.empty()) {

            return false;
        }

        // Eliminar las asignaciones de roles.
        transaccion.exec(R"SQL(

            DELETE FROM academia.usuario_rol

            WHERE id_usuario = $1

        )SQL", pqxx::params{idUsuario});

        // Eliminar solamente la cuenta.
        // El titular permanece en la base de datos.
        auto resultado = transaccion.exec(R"SQL(

            DELETE FROM academia.usuario

            WHERE id_usuario = $1

        )SQL", pqxx::params{idUsuario});

        if (resultado.affected_rows() == 0) {

            return false;
        }

        protegerAdministrador(
            transaccion,
            habiaAdministrador
        );

        transaccion.commit();

        return true;

    } catch (const pqxx::foreign_key_violation&) {

        throw UsuarioVinculado();
    }
}
