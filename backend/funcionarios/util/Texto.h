#pragma once

#include <string>
#include <string_view>
#include <vector>

class Texto {
public:
    static std::string recortar(std::string_view s);
    static std::string colapsarEspacios(std::string_view s);
    static std::string mayusculas(std::string s);
    static std::string minusculas(std::string s);

    // Cuenta caracteres UTF-8, no bytes.
    static std::size_t largo(std::string_view s);
    static std::vector<char32_t> decodificar(std::string_view s);

    // "Académico " -> "academico"
    static std::string normalizarSinTildes(std::string_view s);

    static bool empiezaCon(std::string_view s, std::string_view prefijo);
    static bool contiene(std::string_view s, std::string_view parte);
    static std::string unir(const std::vector<std::string>& partes, std::string_view separador);

    // YYYY-MM-DD
    static std::string fechaDeHoy();

private:
    static bool esEspacio(unsigned char c);
    static void agregarUtf8(std::string& salida, char32_t cp);
    static char32_t letraBase(char32_t cp);
};
