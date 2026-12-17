#include "dominio/Validaciones.h"

#include <regex>

#include "dominio/Excepciones.h"
#include "util/Texto.h"

namespace {
const std::regex PATRON_RUT(R"(^(\d{7,8})-([\dK])$)");
const std::regex PATRON_CORREO(R"(^[A-Za-z0-9._%+\-]+@([A-Za-z0-9.\-]+)$)");
const std::regex PATRON_TELEFONO(R"(^\+?\d{8,15}$)");

bool esCaracterDeNombre(char32_t c) {
    static const std::u32string permitidos = U"ÁÉÍÓÚÜÑáéíóúüñ' -";
    return (c >= U'A' && c <= U'Z') || (c >= U'a' && c <= U'z') || permitidos.find(c) != std::u32string::npos;
}

bool tieneLetraAscii(const std::string& s) {
    for (unsigned char c : s)
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
    return false;
}

bool tieneDigito(const std::string& s) {
    for (unsigned char c : s)
        if (c >= '0' && c <= '9') return true;
    return false;
}
}  // namespace

std::string Validaciones::digitoVerificador(const std::string& cuerpo) {
    int suma = 0, multiplicador = 2;
    for (auto it = cuerpo.rbegin(); it != cuerpo.rend(); ++it) {
        suma += (*it - '0') * multiplicador;
        multiplicador = multiplicador == 7 ? 2 : multiplicador + 1;
    }
    int resto = 11 - (suma % 11);
    if (resto == 11) return "0";
    if (resto == 10) return "K";
    return std::to_string(resto);
}

std::string Validaciones::rut(const std::string& valor) {
    std::string limpio;
    for (char c : valor)
        if (c != '.' && c != ' ') limpio += c;
    limpio = Texto::mayusculas(Texto::recortar(limpio));
    std::smatch coincidencia;
    if (!std::regex_match(limpio, coincidencia, PATRON_RUT))
        throw ValorInvalido("El RUT debe tener el formato 12345678-9.");
    if (digitoVerificador(coincidencia[1].str()) != coincidencia[2].str())
        throw ValorInvalido("El RUT no es válido: el dígito verificador no corresponde.");
    return limpio;
}

std::string Validaciones::correoInstitucional(const std::string& valor) {
    std::string limpio = Texto::recortar(valor);
    std::smatch coincidencia;
    if (!std::regex_match(limpio, coincidencia, PATRON_CORREO))
        throw ValorInvalido("El correo institucional no tiene un formato válido.");
    if (Texto::minusculas(coincidencia[1].str()) != DOMINIO_INSTITUCIONAL)
        throw ValorInvalido("El correo debe ser institucional (@" + DOMINIO_INSTITUCIONAL + ").");
    return limpio;
}

std::string Validaciones::contrasena(const std::string& valor) {
    if (Texto::largo(valor) < LARGO_MINIMO_CONTRASENA)
        throw ValorInvalido("La contraseña debe tener al menos " + std::to_string(LARGO_MINIMO_CONTRASENA) +
                            " caracteres.");
    if (!tieneLetraAscii(valor) || !tieneDigito(valor))
        throw ValorInvalido("La contraseña debe incluir al menos una letra y un número.");
    return valor;
}

std::string Validaciones::nombre(const std::string& valor, const std::string& campo) {
    std::string limpio = Texto::colapsarEspacios(valor);
    if (limpio.empty()) throw ValorInvalido(campo + " es obligatorio.");
    for (char32_t c : Texto::decodificar(limpio))
        if (!esCaracterDeNombre(c)) throw ValorInvalido(campo + " solo puede contener letras y espacios.");
    return limpio;
}

std::optional<std::string> Validaciones::motivo(const std::optional<std::string>& valor) {
    std::string limpio = Texto::colapsarEspacios(valor.value_or(""));
    if (Texto::largo(limpio) > LARGO_MAXIMO_MOTIVO)
        throw ValorInvalido("El motivo no puede superar los " + std::to_string(LARGO_MAXIMO_MOTIVO) + " caracteres.");
    if (limpio.empty()) return std::nullopt;
    return limpio;
}

std::optional<std::string> Validaciones::correoPersonal(const std::optional<std::string>& valor) {
    std::string limpio = Texto::recortar(valor.value_or(""));
    if (limpio.empty()) return std::nullopt;
    if (!std::regex_match(limpio, PATRON_CORREO)) throw ValorInvalido("El correo personal no tiene un formato válido.");
    return limpio;
}

std::optional<std::string> Validaciones::telefono(const std::optional<std::string>& valor) {
    std::string limpio;
    for (char c : valor.value_or(""))
        if (!(c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f' || c == '(' || c == ')' ||
              c == '-'))
            limpio += c;
    if (limpio.empty()) return std::nullopt;
    if (!std::regex_match(limpio, PATRON_TELEFONO))
        throw ValorInvalido("El teléfono debe tener entre 8 y 15 dígitos (puede empezar con +).");
    return limpio;
}

std::optional<std::string> Validaciones::fechaPasada(const std::optional<std::string>& fecha, const std::string& campo) {
    // Con formato YYYY-MM-DD comparar el texto equivale a comparar las fechas.
    if (fecha && *fecha > Texto::fechaDeHoy()) throw ValorInvalido(campo + " no puede ser una fecha futura.");
    return fecha;
}
