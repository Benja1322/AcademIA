
#include "seguridad/TokenService.h"

#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "config/Entorno.h"
#include "seguridad/Cripto.h"

using nlohmann::json;

namespace {

    double ahoraEnSegundos() {
        using namespace std::chrono;

        return duration<double>(
            system_clock::now().time_since_epoch()
        ).count();
    }

    std::optional<double> instante(const json& valor) {
        if (valor.is_number_integer() ||
            valor.is_number_unsigned()) {

            return valor.get<double>();
        }

        if (valor.is_number_float()) {
            double numero = valor.get<double>();

            if (std::isfinite(numero) &&
                std::floor(numero) == numero) {

                return numero;
            }
        }

        return std::nullopt;
    }

    bool identificadorValido(
        const std::string& idUsuario) {

        return !idUsuario.empty() &&
               idUsuario.front() != '0' &&
               idUsuario.find_first_not_of("0123456789") ==
                   std::string::npos;
    }

}

// Constructor con configuracion del entorno.
TokenService::TokenService()
    : TokenService(
        Entorno::obtener("JWT_SECRET_KEY"),
        Entorno::obtenerEntero(
            "JWT_EXPIRATION_MINUTES", 30
        )
    ) {}

// Constructor parametrizado.
TokenService::TokenService(
    std::string claveSecreta,
    int minutosExpiracion)
    : claveSecreta_(std::move(claveSecreta)),
      minutosExpiracion_(minutosExpiracion) {

    if (claveSecreta_.empty()) {
        throw std::runtime_error(
            "Falta configurar JWT_SECRET_KEY"
        );
    }

    if (minutosExpiracion_ <= 0) {
        throw std::runtime_error(
            "JWT_EXPIRATION_MINUTES debe ser mayor a cero."
        );
    }
}

// Generar una huella vinculada a la contraseña actual.
std::string TokenService::generarFirmaContrasena(
    const std::string& idUsuario,
    const std::string& hashContrasena) const {

    if (!identificadorValido(idUsuario)) {
        throw std::invalid_argument(
            "Identificador de usuario invalido."
        );
    }

    if (!hashContrasena.starts_with("$argon2id$")) {
        throw std::invalid_argument(
            "Hash de contraseña invalido."
        );
    }

    // Separar el contexto criptografico de la firma JWT.
    std::string mensaje =
        "academia:pwd_sig:v1:" +
        idUsuario + ":" +
        hashContrasena;

    return Cripto::base64Url(
        Cripto::hmacSha256(
            claveSecreta_,
            mensaje
        )
    );
}

// Generar un token JWT.
std::string TokenService::generarToken(
    const std::string& idUsuario,
    const std::vector<std::string>& roles,
    const std::string& hashContrasena) const {

    auto ahora =
        static_cast<long long>(ahoraEnSegundos());

    json encabezado = {
        {"alg", "HS256"},
        {"typ", "JWT"}
    };

    json datos = {
        {"sub", idUsuario},
        {"roles", roles},
        {"iat", ahora},
        {
            "exp",
            ahora +
            static_cast<long long>(
                minutosExpiracion_
            ) * 60
        },
        {
            "pwd_sig",
            generarFirmaContrasena(
                idUsuario,
                hashContrasena
            )
        }
    };

    std::string firmado =
        Cripto::base64Url(encabezado.dump()) +
        "." +
        Cripto::base64Url(datos.dump());

    return firmado +
        "." +
        Cripto::base64Url(
            Cripto::hmacSha256(
                claveSecreta_,
                firmado
            )
        );
}

// Verificar estructura, firma y vigencia del JWT.
std::optional<TokenService::DatosToken>
TokenService::verificarToken(
    const std::string& token) const {

    try {

        if (token.empty() || token.size() > 8192) {
            return std::nullopt;
        }

        auto punto1 = token.find('.');

        if (punto1 == std::string::npos) {
            return std::nullopt;
        }

        auto punto2 = token.find('.', punto1 + 1);

        if (punto2 == std::string::npos ||
            token.find('.', punto2 + 1) !=
                std::string::npos) {

            return std::nullopt;
        }

        std::string firmado =
            token.substr(0, punto2);

        auto encabezadoTexto =
            Cripto::desdeBase64Url(
                token.substr(0, punto1)
            );

        auto datosTexto =
            Cripto::desdeBase64Url(
                token.substr(
                    punto1 + 1,
                    punto2 - punto1 - 1
                )
            );

        auto firma =
            Cripto::desdeBase64Url(
                token.substr(punto2 + 1)
            );

        if (!encabezadoTexto ||
            !datosTexto ||
            !firma) {

            return std::nullopt;
        }

        json encabezado =
            json::parse(*encabezadoTexto);

        if (!encabezado.is_object() ||
            encabezado.value("alg", "") != "HS256") {

            return std::nullopt;
        }

        if (!Cripto::igualesSeguro(
                *firma,
                Cripto::hmacSha256(
                    claveSecreta_,
                    firmado
                ))) {

            return std::nullopt;
        }

        json datos = json::parse(*datosTexto);

        if (!datos.is_object() ||
            !datos.contains("sub") ||
            !datos.contains("exp") ||
            !datos.contains("iat") ||
            !datos.contains("pwd_sig")) {

            return std::nullopt;
        }

        if (!datos["sub"].is_string() ||
            !datos["pwd_sig"].is_string()) {

            return std::nullopt;
        }

        if (datos.contains("aud")) {
            return std::nullopt;
        }

        if (datos.contains("jti") &&
            !datos["jti"].is_string()) {

            return std::nullopt;
        }

        std::string idUsuario =
            datos["sub"].get<std::string>();

        if (!identificadorValido(idUsuario)) {
            return std::nullopt;
        }

        double ahora = ahoraEnSegundos();

        auto exp = instante(datos["exp"]);
        auto iat = instante(datos["iat"]);

        if (!exp || !iat ||
            *exp <= ahora ||
            *iat > ahora ||
            *exp <= *iat) {

            return std::nullopt;
        }

        if (datos.contains("nbf")) {
            auto nbf = instante(datos["nbf"]);

            if (!nbf || *nbf > ahora) {
                return std::nullopt;
            }
        }

        std::string firmaContrasena =
            datos["pwd_sig"].get<std::string>();

        auto firmaDecodificada =
            Cripto::desdeBase64Url(
                firmaContrasena
            );

        if (!firmaDecodificada ||
            firmaDecodificada->size() != 32) {

            return std::nullopt;
        }

        return DatosToken{
            .idUsuario = idUsuario,
            .firmaContrasena = firmaContrasena
        };

    } catch (const std::exception&) {
        return std::nullopt;
    }
}

// Comprobar que la contraseña no haya cambiado.
bool TokenService::verificarFirmaContrasena(
    const DatosToken& datos,
    const std::string& hashContrasena) const {

    try {

        std::string firmaActual =
            generarFirmaContrasena(
                datos.idUsuario,
                hashContrasena
            );

        return Cripto::igualesSeguro(
            datos.firmaContrasena,
            firmaActual
        );

    } catch (const std::exception&) {
        return false;
    }
}
