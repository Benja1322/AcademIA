#include "dominio/PoliticaPermisos.h"

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"

// Permisos que no se pueden quitar a un rol.
const std::set<std::string>& PoliticaPermisos::obligatorios(
    const std::string& rol
) {

    // Sin perfil:ver no es posible consultar la cuenta
    // ni cambiar la contrasena.
    static const std::set<std::string> comunes = {
        "perfil:ver"
    };

    // Evitan que el sistema quede sin administracion.
    static const std::set<std::string> administrador = {
        "perfil:ver",
        "roles:ver",
        GESTIONAR_ROLES,
        "usuarios:ver",
        "usuarios:editar",
        "usuarios:asignar_admin"
    };

    return rol == CatalogoPermisos::ADMINISTRADOR
        ? administrador
        : comunes;
}

// Motivo por el que un rol no puede recibir un permiso.
std::optional<std::string> PoliticaPermisos::motivoRechazo(
    const std::string& rol,
    const std::string& codigo
) {

    if (rol == CatalogoPermisos::ADMINISTRADOR) {
        return std::nullopt;
    }

    // Ambos permiten obtener cualquier otro permiso.
    if (
        codigo == GESTIONAR_ROLES ||
        codigo == "usuarios:asignar_admin"
    ) {
        return "Reservado al rol Administrador.";
    }

    // La simulacion es del estudiante y de quienes
    // administran su carrera.
    if (
        codigo == VER_SIMULACION &&
        rol == CatalogoPermisos::DOCENTE
    ) {
        return "No disponible para el rol Docente.";
    }

    const std::string modulo =
        CatalogoPermisos::moduloDe(codigo);

    if (
        rol == CatalogoPermisos::ESTUDIANTE &&
        (
            modulo == "usuarios" ||
            modulo == "roles" ||
            modulo == "funcionarios"
        )
    ) {
        return "No disponible para el rol Estudiante.";
    }

    return std::nullopt;
}

// Validar los cambios solicitados sobre un rol.
void PoliticaPermisos::validarCambio(
    const std::string& rol,
    const std::vector<std::string>& agregados,
    const std::vector<std::string>& quitados
) {

    for (const auto& codigo : quitados) {

        if (obligatorios(rol).count(codigo) > 0) {

            throw OperacionNoPermitida(
                "No se puede quitar el permiso " + codigo +
                " al rol " + rol + "."
            );
        }
    }

    for (const auto& codigo : agregados) {

        if (auto motivo = motivoRechazo(rol, codigo)) {

            throw OperacionNoPermitida(
                "No se puede asignar el permiso " + codigo +
                " al rol " + rol + ". " + *motivo
            );
        }
    }
}
