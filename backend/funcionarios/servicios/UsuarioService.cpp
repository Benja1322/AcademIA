
#include "servicios/UsuarioService.h"

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"
#include "util/Registro.h"
#include "util/Texto.h"

using nlohmann::json;

UsuarioService::UsuarioService(
    std::shared_ptr<const UsuarioRepositorio> repositorio)
    : repositorio_(
        repositorio
            ? std::move(repositorio)
            : std::make_shared<UsuarioRepositorio>()) {}

json UsuarioService::listarUsuarios() const {
    std::vector<Usuario> usuarios;

    try {
        usuarios = repositorio_->listar();
    } catch (const std::exception& error) {
        Registro::error(
            "Error al listar usuarios desde la base de datos:",
            error.what()
        );

        return json::array();
    }

    json filas = json::array();

    for (const auto& usuario : usuarios) {
        for (auto& fila : usuario.filasListado()) {
            filas.push_back(std::move(fila));
        }
    }

    return filas;
}

json UsuarioService::resumen() const {
    json resumen = ErrorDeNegocio::traducir(
        ErrorInterno("No se pudo generar el resumen del sistema."),
        "ERROR AL GENERAR RESUMEN:",
        [&] {
            return repositorio_->resumenUsuarios();
        }
    );

    for (auto& fila : resumen["por_rol"]) {
        auto canonico = CatalogoPermisos::rolCanonico(
            fila["rol"].get<std::string>()
        );

        if (canonico) {
            fila["rol"] = *canonico;
        }
    }

    return resumen;
}

UsuarioRepositorio::CuentaCreada UsuarioService::crearUsuario(
    const DatosUsuarioNuevo& datos,
    const Usuario& actor) const {

    Rol nuevoRol = rol(datos.idRol);

    if (nuevoRol.nombre() == CatalogoPermisos::ADMINISTRADOR) {
        exigirPermisoAdmin(actor, "crear");
    }

    auto [apellidoPaterno, apellidoMaterno] =
        separarApellidos(datos.apellidos);

    // El tipo de titular depende del rol asignado.
    auto titular = Persona::crearParaRol(
        nuevoRol.nombre(),
        Persona::Datos{
            .rut = Usuario::normalizarRut(datos.rut),
            .idUsuario = datos.rut,
            .nombres = datos.nombres,
            .apellidoPaterno = apellidoPaterno,
            .apellidoMaterno = apellidoMaterno.empty()
                ? std::nullopt
                : std::optional(apellidoMaterno),
            .correoInstitucional = datos.correoInstitucional,
        }
    );

    Usuario usuario = Usuario::nuevo(
        Usuario::normalizarRut(datos.rut),
        datos.correoInstitucional,
        datos.contrasenaProvisional,
        nuevoRol,
        titular
    );

    // El repositorio genera el identificador y nombre de usuario.
    return ErrorDeNegocio::traducir(
        ErrorInterno("Error interno al crear el usuario."),
        "Error inesperado en base de datos al crear usuario:",
        [&] {
            return repositorio_->crear(usuario);
        }
    );
}

void UsuarioService::actualizarUsuario(
    const std::string& idCrudo,
    const DatosUsuario& datos,
    const Usuario& actor) const {

    std::string idUsuario = Texto::recortar(idCrudo);

    if (idUsuario.empty() ||
        idUsuario.find_first_not_of("0123456789") != std::string::npos ||
        idUsuario.front() == '0') {

        throw DatosInvalidos(
            "Identificador de usuario invalido."
        );
    }

    Rol nuevoRol = rol(datos.idRol);
    Usuario usuario = objetivo(idUsuario);

    bool cambiaRol =
        usuario.roles().size() != 1 ||
        !usuario.tieneRol(nuevoRol.nombre());

    usuario.validarRolCompatible(nuevoRol.nombre());

    if (cambiaRol && actor.idUsuario() == idUsuario) {
        throw OperacionNoPermitida(
            "No puedes cambiar tu propio rol."
        );
    }

    if (cambiaRol &&
        (nuevoRol.nombre() == CatalogoPermisos::ADMINISTRADOR ||
         usuario.esAdministrador())) {

        exigirPermisoAdmin(actor, "asignar o quitar el rol");
    }

    if (usuario.esAdministrador() &&
        nuevoRol.nombre() != CatalogoPermisos::ADMINISTRADOR &&
        usuario.estaActivo()) {

        asegurarOtroAdminActivo(usuario);
    }

    // Los datos personales se gestionan desde el modulo del titular.
    // El nombre de usuario permanece sin modificaciones.
    usuario.asignarRol(nuevoRol);

    ErrorDeNegocio::traducir(
        ErrorInterno("Error interno al actualizar el usuario."),
        "Error al actualizar usuario en DB:",
        [&] {
            repositorio_->actualizar(usuario);
        }
    );
}

void UsuarioService::cambiarEstado(
    const std::string& idCrudo,
    const std::string& nuevoEstado,
    const std::optional<std::string>& motivo,
    const Usuario& actor) const {

    std::string idUsuario = Texto::recortar(idCrudo);

    if (idUsuario.empty() ||
        idUsuario.find_first_not_of("0123456789") != std::string::npos ||
        idUsuario.front() == '0') {

        throw DatosInvalidos(
            "Identificador de usuario invalido."
        );
    }

    Usuario usuario = objetivo(idUsuario);

    if (actor.idUsuario() == idUsuario) {
        throw OperacionNoPermitida(
            "No puedes cambiar el estado de tu propia cuenta."
        );
    }

    if (usuario.esAdministrador()) {
        exigirPermisoAdmin(actor, "cambiar el estado");

        if (nuevoEstado == INACTIVO) {
            asegurarOtroAdminActivo(usuario);
        }
    }

    if (nuevoEstado != ACTIVO && nuevoEstado != INACTIVO) {
        throw DatosInvalidos(
            "Estado de usuario invalido."
        );
    }

    usuario.cambiarEstado(nuevoEstado, motivo);

    OperacionNoPermitida error(
        "Error al cambiar el estado del usuario."
    );

    bool guardado = ErrorDeNegocio::traducir(
        error,
        "Error al cambiar estado en DB:",
        [&] {
            return repositorio_->guardarEstado(usuario);
        }
    );

    if (!guardado) {
        throw error;
    }
}

void UsuarioService::restablecerContrasena(
    const std::string& idCrudo,
    const std::string& contrasenaProvisional,
    const Usuario& actor) const {

    std::string idUsuario = Texto::recortar(idCrudo);

    if (idUsuario.empty() ||
        idUsuario.find_first_not_of("0123456789") != std::string::npos ||
        idUsuario.front() == '0') {

        throw DatosInvalidos(
            "Identificador de usuario invalido."
        );
    }

    if (actor.idUsuario() == idUsuario) {
        throw OperacionNoPermitida(
            "Para cambiar tu propia contraseña usa la opción "
            "de cambio de contraseña de tu perfil."
        );
    }

    Usuario usuario = objetivo(idUsuario);

    if (usuario.esAdministrador()) {
        exigirPermisoAdmin(actor, "restablecer la contraseña");
    }

    usuario.asignarContrasenaProvisional(
        contrasenaProvisional
    );

    bool guardado = ErrorDeNegocio::traducir(
        ErrorInterno(
            "Error interno al restablecer la contraseña."
        ),
        "ERROR AL RESTABLECER CONTRASEÑA (ADMIN):",
        [&] {
            return repositorio_->guardarContrasena(usuario);
        }
    );

    if (!guardado) {
        throw noExiste(idUsuario);
    }
}

void UsuarioService::eliminarUsuario(
    const std::string& idCrudo,
    const Usuario& actor) const {

    std::string idUsuario = Texto::recortar(idCrudo);

    if (idUsuario.empty() ||
        idUsuario.find_first_not_of("0123456789") != std::string::npos ||
        idUsuario.front() == '0') {

        throw DatosInvalidos(
            "Identificador de usuario invalido."
        );
    }

    if (actor.idUsuario() == idUsuario) {
        throw OperacionNoPermitida(
            "No puedes eliminar tu propia cuenta."
        );
    }

    Usuario usuario = objetivo(idUsuario);

    if (usuario.esAdministrador()) {
        exigirPermisoAdmin(actor, "eliminar");
        asegurarOtroAdminActivo(usuario);
    }

    bool eliminado = ErrorDeNegocio::traducir(
        ErrorInterno("Error interno al eliminar el usuario."),
        "ERROR AL ELIMINAR USUARIO EN BD:",
        [&] {
            return repositorio_->eliminar(idUsuario);
        }
    );

    if (!eliminado) {
        throw noExiste(idUsuario);
    }
}

void UsuarioService::cambiarMiContrasena(
    Usuario actor,
    const std::string& actual,
    const std::string& nueva) const {

    actor.cambiarContrasena(actual, nueva);

    if (!repositorio_->guardarContrasena(actor)) {
        throw noExiste(actor.idUsuario());
    }
}

std::pair<std::string, std::string>
UsuarioService::separarApellidos(
    const std::string& apellidos) {

    std::string limpio = Texto::recortar(apellidos);

    auto espacio = limpio.find(' ');

    if (espacio == std::string::npos) {
        return {limpio, ""};
    }

    return {
        limpio.substr(0, espacio),
        limpio.substr(espacio + 1)
    };
}

Rol UsuarioService::rol(int idRol) {
    auto nombre = CatalogoPermisos::nombreRol(idRol);

    if (!nombre) {
        throw DatosInvalidos(
            "Rol inválido (id_rol=" +
            std::to_string(idRol) + ")."
        );
    }

    return Rol(idRol, *nombre);
}

NoEncontrado UsuarioService::noExiste(
    const std::string& idUsuario) {

    return NoEncontrado(
        "No existe un usuario con identificador " +
        idUsuario + "."
    );
}

Usuario UsuarioService::objetivo(
    const std::string& idUsuario) const {

    auto usuario = repositorio_->buscarPorId(idUsuario);

    if (!usuario) {
        throw noExiste(idUsuario);
    }

    return *usuario;
}

void UsuarioService::exigirPermisoAdmin(
    const Usuario& actor,
    const std::string& accion) {

    if (!actor.tienePermiso("usuarios:asignar_admin")) {
        throw AccesoDenegado(
            "Acceso denegado: no tienes permiso para " +
            accion + " a un Administrador."
        );
    }
}

void UsuarioService::asegurarOtroAdminActivo(
    const Usuario& objetivo) const {

    if (repositorio_->contarAdminsActivos(
            objetivo.idUsuario()) == 0) {

        throw Conflicto(
            "Operación bloqueada: el sistema debe tener "
            "al menos un Administrador activo."
        );
    }
}
