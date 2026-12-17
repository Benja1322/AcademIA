#pragma once

#include <optional>
#include <string>

#include "repositorios/RecuperacionRepositorio.h"
#include "repositorios/UsuarioRepositorio.h"
#include "servicios/CorreoService.h"

// "¿Olvidaste tu contraseña?": se envía al correo institucional un enlace de un solo uso
// {FRONTEND_URL}/restablecer-contrasena?token=... que vence a los RECUPERACION_EXPIRACION_MINUTOS.
class RecuperacionService {
public:
    RecuperacionService();

    // No avisa si la cuenta no existe, para no revelar quién está registrado.
    void solicitar(const std::string& identificador) const;
    bool tokenVigente(const std::string& token) const;
    // La contraseña ya debe venir validada. Lanza EnlaceInvalido o CuentaInhabilitada.
    void restablecer(const std::string& token, const std::string& contrasenaNueva) const;

private:
    static constexpr int SEGUNDOS_ENTRE_SOLICITUDES = 60;

    static std::string hashToken(const std::string& token);
    std::optional<Correo> prepararCorreo(const std::string& identificador) const;

    RecuperacionRepositorio repositorio_;
    UsuarioRepositorio usuarios_;
    int minutosVigencia_;
    std::string urlFrontend_;
};
