#include "servicios/RecuperacionService.h"

#include "config/Entorno.h"
#include "dominio/Excepciones.h"
#include "seguridad/Cripto.h"
#include "seguridad/Hasher.h"

RecuperacionService::RecuperacionService()
    : minutosVigencia_(Entorno::obtenerEntero("RECUPERACION_EXPIRACION_MINUTOS", 30)),
      urlFrontend_(Entorno::obtener("FRONTEND_URL", "http://localhost:3000")) {
    while (!urlFrontend_.empty() && urlFrontend_.back() == '/') urlFrontend_.pop_back();
}

std::string RecuperacionService::hashToken(const std::string& token) { return Cripto::sha256Hex(token); }

std::optional<Correo> RecuperacionService::prepararCorreo(const std::string& identificador) const {
    auto cuenta = usuarios_.buscarPorCredencial(identificador);
    if (!cuenta || !cuenta->estaActivo()) return std::nullopt;
    if (cuenta->correoInstitucional().empty()) return std::nullopt;
    if (repositorio_.solicitudReciente(cuenta->idUsuario(), SEGUNDOS_ENTRE_SOLICITUDES)) return std::nullopt;

    std::string token = Cripto::tokenUrlSeguro(32);
    repositorio_.crear(cuenta->idUsuario(), hashToken(token), minutosVigencia_);

    std::string enlace = urlFrontend_ + "/restablecer-contrasena?token=" + token;
    std::string cuerpo =
        "Hola " + cuenta->nombreUsuario() +
        ",\n\n"
        "Recibimos una solicitud para restablecer la contraseña de tu cuenta en AcademIA.\n"
        "Para definir una nueva contraseña, abre el siguiente enlace:\n\n" +
        enlace + "\n\nEl enlace vence en " + std::to_string(minutosVigencia_) +
        " minutos y solo puede usarse una vez.\n"
        "Si no solicitaste este cambio, ignora este correo: tu contraseña actual seguirá funcionando.\n";
    return Correo{cuenta->correoInstitucional(), "AcademIA - Restablecer contraseña", cuerpo};
}

void RecuperacionService::solicitar(const std::string& identificador) const {
    if (auto correo = prepararCorreo(identificador)) CorreoService::enviarEnSegundoPlano(std::move(*correo));
}

bool RecuperacionService::tokenVigente(const std::string& token) const {
    return !token.empty() && repositorio_.esVigente(hashToken(token));
}

void RecuperacionService::restablecer(const std::string& token, const std::string& contrasenaNueva) const {
    if (token.empty()) throw EnlaceInvalido();
    repositorio_.consumir(hashToken(token), Hasher::hash(contrasenaNueva));
}
