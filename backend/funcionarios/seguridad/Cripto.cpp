#include "seguridad/Cripto.h"

#include <stdexcept>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

namespace {
const char* ALFABETO = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string codificar(std::string_view datos, bool url) {
    std::string salida;
    std::size_t i = 0;
    while (i + 2 < datos.size()) {
        unsigned n = (static_cast<unsigned char>(datos[i]) << 16) | (static_cast<unsigned char>(datos[i + 1]) << 8) |
                     static_cast<unsigned char>(datos[i + 2]);
        salida += ALFABETO[(n >> 18) & 63];
        salida += ALFABETO[(n >> 12) & 63];
        salida += ALFABETO[(n >> 6) & 63];
        salida += ALFABETO[n & 63];
        i += 3;
    }
    std::size_t resto = datos.size() - i;
    if (resto) {
        unsigned n = static_cast<unsigned char>(datos[i]) << 16;
        if (resto == 2) n |= static_cast<unsigned char>(datos[i + 1]) << 8;
        salida += ALFABETO[(n >> 18) & 63];
        salida += ALFABETO[(n >> 12) & 63];
        if (resto == 2) salida += ALFABETO[(n >> 6) & 63];
        if (!url) salida += resto == 2 ? "=" : "==";
    }
    if (url)
        for (char& c : salida) c = c == '+' ? '-' : c == '/' ? '_' : c;
    return salida;
}
}  // namespace

std::string Cripto::bytesAleatorios(std::size_t cantidad) {
    std::string bytes(cantidad, '\0');
    if (RAND_bytes(reinterpret_cast<unsigned char*>(bytes.data()), static_cast<int>(cantidad)) != 1)
        throw std::runtime_error("No se pudieron generar bytes aleatorios");
    return bytes;
}

std::string Cripto::tokenUrlSeguro(std::size_t bytes) { return base64Url(bytesAleatorios(bytes)); }

std::string Cripto::base64Url(std::string_view datos) { return codificar(datos, true); }

std::string Cripto::base64(std::string_view datos) { return codificar(datos, false); }

std::optional<std::string> Cripto::desdeBase64Url(std::string_view texto) {
    std::string salida;
    unsigned acumulado = 0;
    int bits = 0;
    for (char c : texto) {
        int valor;
        if (c >= 'A' && c <= 'Z') valor = c - 'A';
        else if (c >= 'a' && c <= 'z') valor = c - 'a' + 26;
        else if (c >= '0' && c <= '9') valor = c - '0' + 52;
        else if (c == '-' || c == '+') valor = 62;
        else if (c == '_' || c == '/') valor = 63;
        else if (c == '=') break;
        else return std::nullopt;
        acumulado = (acumulado << 6) | static_cast<unsigned>(valor);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            salida += static_cast<char>((acumulado >> bits) & 0xFF);
        }
    }
    return salida;
}

std::string Cripto::hmacSha256(std::string_view clave, std::string_view datos) {
    unsigned char resultado[EVP_MAX_MD_SIZE];
    unsigned int largo = 0;
    HMAC(EVP_sha256(), clave.data(), static_cast<int>(clave.size()), reinterpret_cast<const unsigned char*>(datos.data()),
         datos.size(), resultado, &largo);
    return std::string(reinterpret_cast<char*>(resultado), largo);
}

std::string Cripto::sha256Hex(std::string_view datos) {
    unsigned char resumen[EVP_MAX_MD_SIZE];
    unsigned int largo = 0;
    EVP_Digest(datos.data(), datos.size(), resumen, &largo, EVP_sha256(), nullptr);
    static const char* HEX = "0123456789abcdef";
    std::string salida;
    for (unsigned int i = 0; i < largo; ++i) {
        salida += HEX[resumen[i] >> 4];
        salida += HEX[resumen[i] & 15];
    }
    return salida;
}

bool Cripto::igualesSeguro(std::string_view a, std::string_view b) {
    return a.size() == b.size() && CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0;
}
