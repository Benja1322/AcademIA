#pragma once

#include <optional>
#include <string>
#include <string_view>

class Cripto {
public:
    static std::string bytesAleatorios(std::size_t cantidad);
    // Solo usa [A-Za-z0-9_-], así que puede ir en una URL sin codificar.
    static std::string tokenUrlSeguro(std::size_t bytes = 32);

    static std::string base64Url(std::string_view datos);
    static std::optional<std::string> desdeBase64Url(std::string_view texto);
    static std::string base64(std::string_view datos);

    static std::string hmacSha256(std::string_view clave, std::string_view datos);
    static std::string sha256Hex(std::string_view datos);
    // Tiempo constante, para no filtrar información por el tiempo de respuesta.
    static bool igualesSeguro(std::string_view a, std::string_view b);
};
