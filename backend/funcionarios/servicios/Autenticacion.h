#pragma once

#include <memory>
#include <string>

#include "modelos/Usuario.h"
#include "repositorios/UsuarioRepositorio.h"
#include "seguridad/TokenService.h"

class Autenticacion {
public:
    explicit Autenticacion(std::shared_ptr<const UsuarioRepositorio> repositorio = nullptr,
                           std::shared_ptr<const TokenService> tokens = nullptr);

    Usuario iniciarSesion(const std::string& identificador, const std::string& contrasena) const;
    std::string emitirToken(const Usuario& usuario) const;
    // Los roles se leen de la BD y no del token, así un cambio de rol o una inhabilitación
    // se aplica en la siguiente petición.
    Usuario usuarioDelToken(const std::string& token) const;

private:
    const TokenService& tokens() const;
    static const Usuario& usuarioDeRelleno();

    std::shared_ptr<const UsuarioRepositorio> repositorio_;
    mutable std::shared_ptr<const TokenService> tokens_;
};
