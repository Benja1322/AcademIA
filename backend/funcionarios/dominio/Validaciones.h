#pragma once

#include <optional>
#include <string>

// Cada método devuelve el valor normalizado o lanza ValorInvalido con el mensaje para el usuario.
class Validaciones {
public:
    static inline const std::string DOMINIO_INSTITUCIONAL = "academia.cl";
    static constexpr std::size_t LARGO_MINIMO_CONTRASENA = 8;
    static constexpr std::size_t LARGO_MAXIMO_MOTIVO = 255;

    // Módulo 11.
    static std::string digitoVerificador(const std::string& cuerpo);

    // "12.345.678-k" -> "12345678-K"
    static std::string rut(const std::string& valor);
    static std::string correoInstitucional(const std::string& valor);
    static std::string contrasena(const std::string& valor);
    static std::string nombre(const std::string& valor, const std::string& campo = "El nombre");
    static std::optional<std::string> motivo(const std::optional<std::string>& valor);
    static std::optional<std::string> correoPersonal(const std::optional<std::string>& valor);
    // "+56 9 1234-5678" -> "+56912345678"
    static std::optional<std::string> telefono(const std::optional<std::string>& valor);
    static std::optional<std::string> fechaPasada(const std::optional<std::string>& fecha, const std::string& campo);
};
