#include "util/Texto.h"

#include <algorithm>
#include <cctype>
#include <ctime>

bool Texto::esEspacio(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

void Texto::agregarUtf8(std::string& salida, char32_t cp) {
    if (cp < 0x80) {
        salida += static_cast<char>(cp);
    } else if (cp < 0x800) {
        salida += static_cast<char>(0xC0 | (cp >> 6));
        salida += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        salida += static_cast<char>(0xE0 | (cp >> 12));
        salida += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        salida += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        salida += static_cast<char>(0xF0 | (cp >> 18));
        salida += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        salida += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        salida += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

char32_t Texto::letraBase(char32_t cp) {
    static const std::u32string con = U"ÀÁÂÃÄÅàáâãäåÈÉÊËèéêëÌÍÎÏìíîïÒÓÔÕÖòóôõöÙÚÛÜùúûüÑñÇçÝýÿ";
    static const std::u32string sin = U"AAAAAAaaaaaaEEEEeeeeIIIIiiiiOOOOOoooooUUUUuuuuNnCcYyy";
    auto pos = con.find(cp);
    return pos == std::u32string::npos ? cp : sin[pos];
}

std::string Texto::recortar(std::string_view s) {
    std::size_t inicio = 0, fin = s.size();
    while (inicio < fin && esEspacio(static_cast<unsigned char>(s[inicio]))) ++inicio;
    while (fin > inicio && esEspacio(static_cast<unsigned char>(s[fin - 1]))) --fin;
    return std::string(s.substr(inicio, fin - inicio));
}

std::string Texto::colapsarEspacios(std::string_view s) {
    std::string salida;
    std::string palabra;
    for (char c : s) {
        if (esEspacio(static_cast<unsigned char>(c))) {
            if (!palabra.empty()) {
                if (!salida.empty()) salida += ' ';
                salida += palabra;
                palabra.clear();
            }
        } else {
            palabra += c;
        }
    }
    if (!palabra.empty()) {
        if (!salida.empty()) salida += ' ';
        salida += palabra;
    }
    return salida;
}

std::string Texto::mayusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

std::string Texto::minusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::vector<char32_t> Texto::decodificar(std::string_view s) {
    std::vector<char32_t> puntos;
    for (std::size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        int extra = c < 0x80 ? 0 : (c >> 5) == 0x6 ? 1 : (c >> 4) == 0xE ? 2 : (c >> 3) == 0x1E ? 3 : -1;
        if (extra < 0 || i + static_cast<std::size_t>(extra) >= s.size() + (extra == 0 ? 1 : 0)) {
            puntos.push_back(c);
            ++i;
            continue;
        }
        char32_t cp = extra == 0 ? c : extra == 1 ? (c & 0x1F) : extra == 2 ? (c & 0x0F) : (c & 0x07);
        bool valido = true;
        for (int k = 1; k <= extra; ++k) {
            unsigned char sig = static_cast<unsigned char>(s[i + k]);
            if ((sig >> 6) != 0x2) {
                valido = false;
                break;
            }
            cp = (cp << 6) | (sig & 0x3F);
        }
        if (!valido) {
            puntos.push_back(c);
            ++i;
            continue;
        }
        puntos.push_back(cp);
        i += static_cast<std::size_t>(extra) + 1;
    }
    return puntos;
}

std::size_t Texto::largo(std::string_view s) { return decodificar(s).size(); }

std::string Texto::normalizarSinTildes(std::string_view s) {
    std::string salida;
    for (char32_t cp : decodificar(recortar(s))) agregarUtf8(salida, letraBase(cp));
    return minusculas(salida);
}

bool Texto::empiezaCon(std::string_view s, std::string_view prefijo) {
    return s.size() >= prefijo.size() && s.substr(0, prefijo.size()) == prefijo;
}

bool Texto::contiene(std::string_view s, std::string_view parte) { return s.find(parte) != std::string_view::npos; }

std::string Texto::unir(const std::vector<std::string>& partes, std::string_view separador) {
    std::string salida;
    for (std::size_t i = 0; i < partes.size(); ++i) {
        if (i) salida += separador;
        salida += partes[i];
    }
    return salida;
}

std::string Texto::fechaDeHoy() {
    std::time_t ahora = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &ahora);
#else
    localtime_r(&ahora, &local);
#endif
    char buffer[11];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &local);
    return buffer;
}

