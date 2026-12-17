
#include "servicios/Autenticacion.h"

#include "dominio/Excepciones.h"
#include "seguridad/Hasher.h"
#include "util/Texto.h"

namespace {

    bool identificadorValido(
        const std::string& idUsuario) {

        return !idUsuario.empty() &&
               idUsuario.front() != '0' &&
               idUsuario.find_first_not_of("0123456789") ==
                   std::string::npos;
    }

    void validarCuenta(const Usuario& usuario) {

        usuario.asegurarActivo();

        if (!usuario.titular()) {
            throw AccesoDenegado(
                "La cuenta no tiene un titular asociado."
            );
        }

        if (!usuario.titular()->estaActivo()) {
            throw AccesoDenegado(
                "El titular de la cuenta se encuentra inactivo."
            );
        }

        if (usuario.nombresRoles().empty()) {
            throw AccesoDenegado(
                "Tu cuenta no tiene un rol asignado. "
                "Contacta a un administrador."
            );
        }
    }

}

Autenticacion::Autenticacion(
    std::shared_ptr<const UsuarioRepositorio> repositorio,
    std::shared_ptr<const TokenService> tokens)
    : repositorio_(
        repositorio
            ? std::move(repositorio)
            : std::make_shared<UsuarioRepositorio>()),
      tokens_(
        tokens
            ? std::move(tokens)
            : std::make_shared<TokenService>()) {}

const TokenService& Autenticacion::tokens() const {
    return *tokens_;
}

const Usuario& Autenticacion::usuarioDeRelleno() {

    static const Usuario relleno = Usuario::deRelleno(
        Hasher::hash("credencial-invalida")
    );

    return relleno;
}

Usuario Autenticacion::iniciarSesion(
    const std::string& identificador,
    const std::string& contrasena) const {

    std::string nombreUsuario =
        Texto::recortar(identificador);

    if (nombreUsuario.empty() ||
        nombreUsuario.size() > 100 ||
        contrasena.empty()) {

        throw CredencialesInvalidas();
    }

    auto usuario = ErrorDeNegocio::traducir(
        ErrorInterno(
            "No se pudo iniciar sesión. Inténtalo nuevamente."
        ),
        "ERROR EN LOGIN:",
        [&] {
            return repositorio_->buscarPorCredencial(
                nombreUsuario
            );
        }
    );

    // Verificar una contraseña incluso cuando
    // el usuario no existe.
    bool contrasenaValida =
        (usuario ? *usuario : usuarioDeRelleno())
            .verificarContrasena(contrasena);

    if (!usuario || !contrasenaValida) {
        throw CredencialesInvalidas();
    }

    if (!identificadorValido(usuario->idUsuario())) {
        throw ErrorInterno(
            "Identificador de cuenta inválido."
        );
    }

    validarCuenta(*usuario);

    return *usuario;
}

std::string Autenticacion::emitirToken(
    const Usuario& usuario) const {

    if (!identificadorValido(usuario.idUsuario())) {
        throw NoAutenticado(
            "Identificador de usuario inválido."
        );
    }

    validarCuenta(usuario);

    // Vincular el token al hash actual de la contraseña.
    return tokens().generarToken(
        usuario.idUsuario(),
        usuario.nombresRoles(),
        usuario.contrasena()
    );
}

Usuario Autenticacion::usuarioDelToken(
    const std::string& token) const {

    // Verificar la firma y vigencia del JWT.
    auto datosToken = tokens().verificarToken(token);

    if (!datosToken ||
        !identificadorValido(datosToken->idUsuario)) {

        throw NoAutenticado(
            "Token inválido o expirado."
        );
    }

    // Recuperar la información actual de la cuenta.
    auto usuario = repositorio_->buscarPorId(
        datosToken->idUsuario
    );

    if (!usuario) {
        throw NoAutenticado(
            "Usuario no encontrado."
        );
    }

    // Comprobar que la contraseña no haya cambiado
    // desde la emisión del token.
    if (!tokens().verificarFirmaContrasena(
            *datosToken,
            usuario->contrasena())) {

        throw NoAutenticado(
            "La sesión ya no es válida. "
            "Debes iniciar sesión nuevamente."
        );
    }

    // Validar el estado actual de la cuenta,
    // su titular y los roles asignados.
    validarCuenta(*usuario);

    return *usuario;
}
