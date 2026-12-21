#include "repositorios/FuncionarioRepositorio.h"

#include "dominio/Excepciones.h"

using nlohmann::json;

namespace {

    const std::string CONSULTA_FUNCIONARIOS = R"SQL(

        SELECT
            f.rut,
            f.nombres,
            f.apellido_paterno,

            COALESCE(
                f.apellido_materno,
                ''
            ) AS apellido_materno,

            f.correo_institucional,
            f.estado,

            COALESCE(
                STRING_AGG(
                    DISTINCT r.nombre,
                    ', ' ORDER BY r.nombre
                ),
                ''
            ) AS rol

        FROM academia.funcionario f

        LEFT JOIN academia.usuario u
            ON u.rut_funcionario = f.rut

        LEFT JOIN academia.usuario_rol ur
            ON ur.id_usuario = u.id_usuario

        LEFT JOIN academia.rol r
            ON r.id_rol = ur.id_rol

    )SQL";

    const std::string AGRUPACION_FUNCIONARIOS = R"SQL(

        GROUP BY
            f.rut,
            f.nombres,
            f.apellido_paterno,
            f.apellido_materno,
            f.correo_institucional,
            f.estado

        ORDER BY
            f.apellido_paterno,
            f.apellido_materno,
            f.nombres,
            f.rut

    )SQL";

}

// ==========================================
// LISTAR FUNCIONARIOS
// ==========================================

json FuncionarioRepositorio::listar(
    const std::optional<std::string>& carreras
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    const auto resultado = transaccion.exec_params(
        CONSULTA_FUNCIONARIOS + R"SQL(
            WHERE $1::int[] IS NULL
               OR EXISTS (
                    SELECT 1
                    FROM academia.carrera_funcionario cf
                    WHERE cf.rut_funcionario = f.rut
                      AND cf.id_carrera = ANY($1::int[])
               )
        )SQL" +
        AGRUPACION_FUNCIONARIOS,
        carreras
    );

    return BaseDatos::resultadoAJson(resultado);

}

// ==========================================
// OBTENER FUNCIONARIO
// ==========================================

json FuncionarioRepositorio::obtener(
    const std::string& rut
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    const auto resultado = transaccion.exec_params(

        CONSULTA_FUNCIONARIOS +

        " WHERE f.rut = $1 " +

        AGRUPACION_FUNCIONARIOS,

        rut

    );

    if (resultado.empty()) {

        throw NoEncontrado(
            "El funcionario indicado no existe."
        );

    }

    return BaseDatos::resultadoAJson(
        resultado
    ).at(0);

}

// ==========================================
// REGISTRAR FUNCIONARIO
// ==========================================

void FuncionarioRepositorio::registrar(
    const DatosFichaFuncionario& datos
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    try {

        transaccion.exec_params(R"SQL(

            INSERT INTO academia.funcionario (

                rut,
                nombres,
                apellido_paterno,
                apellido_materno,
                correo_institucional,
                estado

            )

            VALUES (

                $1,
                $2,
                $3,
                NULLIF($4, ''),
                $5,
                TRUE

            )

        )SQL",

            datos.rut,
            datos.nombres,
            datos.apellidoPaterno,
            datos.apellidoMaterno,
            datos.correoInstitucional

        );

        transaccion.commit();

    } catch (const pqxx::unique_violation&) {

        throw Conflicto(
            "El RUT o correo institucional "
            "ya se encuentra registrado."
        );

    } catch (const pqxx::check_violation&) {

        throw DatosInvalidos(
            "Los datos del funcionario no cumplen "
            "las restricciones de la base de datos."
        );

    } catch (const pqxx::sql_error& error) {

        if (error.sqlstate() == "P0001") {

            throw Conflicto(
                "El registro del funcionario no cumple "
                "las reglas de compatibilidad institucional."
            );

        }

        throw;

    }

}

// ==========================================
// ACTUALIZAR FUNCIONARIO
// ==========================================

void FuncionarioRepositorio::actualizar(
    const DatosFichaFuncionario& datos
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    try {

        const auto resultado =
            transaccion.exec_params(R"SQL(

                UPDATE academia.funcionario

                SET
                    nombres = $2,
                    apellido_paterno = $3,
                    apellido_materno = NULLIF($4, ''),
                    correo_institucional = $5

                WHERE rut = $1

                RETURNING rut

            )SQL",

                datos.rut,
                datos.nombres,
                datos.apellidoPaterno,
                datos.apellidoMaterno,
                datos.correoInstitucional

            );

        if (resultado.empty()) {

            throw NoEncontrado(
                "El funcionario indicado no existe."
            );

        }

        transaccion.commit();

    } catch (const pqxx::unique_violation&) {

        throw Conflicto(
            "El correo institucional ya se encuentra "
            "registrado por otro funcionario."
        );

    } catch (const pqxx::check_violation&) {

        throw DatosInvalidos(
            "Los datos del funcionario no cumplen "
            "las restricciones de la base de datos."
        );

    }

}

// ==========================================
// CAMBIAR ESTADO DEL FUNCIONARIO
// ==========================================

void FuncionarioRepositorio::cambiarEstado(
    const std::string& rut,
    bool estado
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    try {

        const auto funcionario =
            transaccion.exec_params(R"SQL(

                SELECT
                    rut,
                    estado

                FROM academia.funcionario

                WHERE rut = $1

                FOR UPDATE

            )SQL", rut);

        if (funcionario.empty()) {

            throw NoEncontrado(
                "El funcionario indicado no existe."
            );

        }

        const bool estadoActual =
            funcionario[0]["estado"].as<bool>();

        if (estadoActual == estado) {

            transaccion.commit();

            return;

        }

        if (!estado) {

            const auto cursos =
                transaccion.exec_params(R"SQL(

                    SELECT EXISTS (

                        SELECT 1

                        FROM academia.curso

                        WHERE rut_funcionario = $1

                        AND estado = TRUE

                    ) AS tiene_cursos_activos

                )SQL", rut);

            if (
                cursos[0]["tiene_cursos_activos"]
                    .as<bool>()
            ) {

                throw Conflicto(
                    "No se puede inhabilitar un funcionario "
                    "con cursos activos asignados."
                );

            }

        }

        transaccion.exec_params(R"SQL(

            UPDATE academia.funcionario

            SET estado = $2

            WHERE rut = $1

        )SQL",

            rut,
            estado

        );

        transaccion.commit();

    } catch (const pqxx::sql_error& error) {

        if (error.sqlstate() == "P0001") {

            throw Conflicto(
                "El cambio de estado no cumple "
                "las reglas institucionales."
            );

        }

        throw;

    }

}

// ==========================================
// LISTAR ASOCIACIONES INSTITUCIONALES
// ==========================================

json FuncionarioRepositorio::listarAsociaciones(
    const std::string& rut
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    const auto funcionario =
        transaccion.exec_params(R"SQL(

            SELECT rut

            FROM academia.funcionario

            WHERE rut = $1

        )SQL", rut);

    if (funcionario.empty()) {

        throw NoEncontrado(
            "El funcionario indicado no existe."
        );

    }

    const auto resultado =
        transaccion.exec_params(R"SQL(

            SELECT

                cf.id_carrera,
                cf.rut_funcionario,
                cf.cargo,

                c.nombre AS nombre_carrera,
                c.estado AS estado_carrera

            FROM academia.carrera_funcionario cf

            INNER JOIN academia.carrera c

                ON c.id_carrera = cf.id_carrera

            WHERE cf.rut_funcionario = $1

            ORDER BY
                c.nombre,
                cf.cargo,
                cf.id_carrera

        )SQL", rut);

    return BaseDatos::resultadoAJson(resultado);

}

// ==========================================
// ASOCIAR FUNCIONARIO A UNA CARRERA
// ==========================================

void FuncionarioRepositorio::asociarCarrera(
    const std::string& rut,
    int idCarrera,
    const std::string& cargo
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    try {

        // Verificar la carrera.

        const auto carrera =
            transaccion.exec_params(R"SQL(

                SELECT
                    id_carrera,
                    estado

                FROM academia.carrera

                WHERE id_carrera = $1

                FOR SHARE

            )SQL", idCarrera);

        if (carrera.empty()) {

            throw NoEncontrado(
                "La carrera indicada no existe."
            );

        }

        if (!carrera[0]["estado"].as<bool>()) {

            throw Conflicto(
                "La carrera se encuentra inhabilitada."
            );

        }

        // Verificar el funcionario.

        const auto funcionario =
            transaccion.exec_params(R"SQL(

                SELECT
                    rut,
                    estado

                FROM academia.funcionario

                WHERE rut = $1

                FOR UPDATE

            )SQL", rut);

        if (funcionario.empty()) {

            throw NoEncontrado(
                "El funcionario indicado no existe."
            );

        }

        if (!funcionario[0]["estado"].as<bool>()) {

            throw Conflicto(
                "El funcionario se encuentra inhabilitado."
            );

        }

        // Evitar cargos duplicados por diferencias
        // de mayusculas o espacios.

        const auto existente =
            transaccion.exec_params(R"SQL(

                SELECT 1

                FROM academia.carrera_funcionario

                WHERE id_carrera = $1

                AND rut_funcionario = $2

                AND LOWER(TRIM(cargo)) =
                    LOWER(TRIM($3::text))

            )SQL",

                idCarrera,
                rut,
                cargo

            );

        if (!existente.empty()) {

            throw Conflicto(
                "El funcionario ya posee este cargo "
                "en la carrera seleccionada."
            );

        }

        // Registrar la asociacion institucional.

        transaccion.exec_params(R"SQL(

            INSERT INTO academia.carrera_funcionario (

                id_carrera,
                rut_funcionario,
                cargo

            )

            VALUES (

                $1,
                $2,
                $3

            )

        )SQL",

            idCarrera,
            rut,
            cargo

        );

        transaccion.commit();

    } catch (const pqxx::unique_violation&) {

        throw Conflicto(
            "La asociacion institucional ya existe."
        );

    } catch (const pqxx::foreign_key_violation&) {

        throw Conflicto(
            "La carrera o el funcionario "
            "ya no se encuentra disponible."
        );

    } catch (const pqxx::check_violation&) {

        throw DatosInvalidos(
            "El cargo indicado no es valido."
        );

    } catch (const pqxx::sql_error& error) {

        if (error.sqlstate() == "P0001") {

            throw Conflicto(
                "No se puede registrar la asociacion "
                "debido a las reglas institucionales."
            );

        }

        throw;

    }

}

// ==========================================
// ELIMINAR ASOCIACION INSTITUCIONAL
// ==========================================

void FuncionarioRepositorio::eliminarAsociacion(
    const std::string& rut,
    int idCarrera,
    const std::string& cargo
) const {

    auto conexion = db_.conectar();

    pqxx::work transaccion(conexion);

    try {

        const auto funcionario =
            transaccion.exec_params(R"SQL(

                SELECT rut

                FROM academia.funcionario

                WHERE rut = $1

                FOR UPDATE

            )SQL", rut);

        if (funcionario.empty()) {

            throw NoEncontrado(
                "El funcionario indicado no existe."
            );

        }

        const auto resultado =
            transaccion.exec_params(R"SQL(

                DELETE FROM academia.carrera_funcionario

                WHERE id_carrera = $1

                AND rut_funcionario = $2

                AND cargo = $3

                RETURNING id_carrera

            )SQL",

                idCarrera,
                rut,
                cargo

            );

        if (resultado.empty()) {

            throw NoEncontrado(
                "La asociacion institucional no existe."
            );

        }

        transaccion.commit();

    } catch (const pqxx::foreign_key_violation&) {

        throw Conflicto(
            "La asociacion posee registros dependientes."
        );

    } catch (const pqxx::sql_error& error) {

        if (error.sqlstate() == "P0001") {

            throw Conflicto(
                "No se puede retirar el cargo porque "
                "existen roles o cursos que dependen de "
                "esta asociacion institucional, o existe "
                "una inconsistencia institucional."
            );

        }

        throw;

    }

}