#include "http/CuerpoJson.h"

#include <cmath>
#include <regex>

#include "util/Texto.h"

using nlohmann::json;

namespace {
bool esTipoJson(const std::string& tipoContenido) {
    std::string tipo = Texto::minusculas(Texto::recortar(tipoContenido.substr(0, tipoContenido.find(';'))));
    if (tipo.empty()) return true;
    if (!Texto::empiezaCon(tipo, "application/")) return false;
    std::string subtipo = tipo.substr(12);
    return subtipo == "json" || (subtipo.size() > 5 && subtipo.substr(subtipo.size() - 5) == "+json");
}

bool fechaValida(const std::string& valor) {
    static const std::regex formato(R"(^(\d{4})-(\d{2})-(\d{2})$)");
    std::smatch partes;
    if (!std::regex_match(valor, partes, formato)) return false;
    int anio = std::stoi(partes[1]), mes = std::stoi(partes[2]), dia = std::stoi(partes[3]);
    if (anio < 1 || mes < 1 || mes > 12 || dia < 1) return false;
    static const int diasPorMes[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool bisiesto = (anio % 4 == 0 && anio % 100 != 0) || anio % 400 == 0;
    return dia <= diasPorMes[mes - 1] + (mes == 2 && bisiesto ? 1 : 0);
}
}  // namespace

CuerpoJson::CuerpoJson(const std::string& cuerpo, const std::string& tipoContenido) {
    if (cuerpo.empty()) {
        vacio_ = true;
        return;
    }
    if (!esTipoJson(tipoContenido)) return;
    try {
        datos_ = json::parse(cuerpo);
    } catch (const json::parse_error& error) {
        std::size_t posicion = error.byte > 0 ? error.byte - 1 : 0;
        throw ErrorValidacion({{std::to_string(posicion), "JSON decode error"}});
    }
    esObjeto_ = datos_.is_object();
}

const json* CuerpoJson::valor(const std::string& campo, bool obligatorio) {
    if (vacio_ || !esObjeto_) return nullptr;  // verificar() informa este error
    auto it = datos_.find(campo);
    if (it == datos_.end()) {
        if (obligatorio) error(campo, "Field required");
        return nullptr;
    }
    return &*it;
}

bool CuerpoJson::aplicar(const std::string& campo, const std::function<void()>& validacion) {
    try {
        validacion();
        return true;
    } catch (const ValorInvalido& invalido) {
        error(campo, invalido.what());
        return false;
    }
}

std::string CuerpoJson::texto(const std::string& campo, const Validador& validador,
                              std::optional<std::size_t> largoMaximo) {
    const json* v = valor(campo, true);
    if (!v) return "";
    if (!v->is_string()) {
        error(campo, "Input should be a valid string");
        return "";
    }
    std::string resultado = v->get<std::string>();
    if (largoMaximo && Texto::largo(resultado) > *largoMaximo) {
        error(campo, "String should have at most " + std::to_string(*largoMaximo) + " characters");
        return "";
    }
    if (validador) aplicar(campo, [&] { resultado = validador(resultado); });
    return resultado;
}

std::string CuerpoJson::textoConDefecto(const std::string& campo, const std::string& porDefecto,
                                        const Validador& validador) {
    const json* v = valor(campo, false);
    if (!v) return porDefecto;  // el valor por defecto no se valida
    if (!v->is_string()) {
        error(campo, "Input should be a valid string");
        return porDefecto;
    }
    std::string resultado = v->get<std::string>();
    if (validador) aplicar(campo, [&] { resultado = validador(resultado); });
    return resultado;
}

std::optional<std::string> CuerpoJson::textoOpcional(const std::string& campo, const ValidadorOpcional& validador) {
    const json* v = valor(campo, false);
    if (!v) return std::nullopt;
    std::optional<std::string> resultado;
    if (v->is_string()) {
        resultado = v->get<std::string>();
    } else if (!v->is_null()) {
        error(campo, "Input should be a valid string");
        return std::nullopt;
    }
    if (validador) aplicar(campo, [&] { resultado = validador(resultado); });
    return resultado;
}

int CuerpoJson::entero(const std::string& campo, std::optional<int> porDefecto) {
    const json* v = valor(campo, !porDefecto.has_value());
    if (!v) return porDefecto.value_or(0);
    if (v->is_number_integer() || v->is_number_unsigned()) return v->get<int>();
    if (v->is_boolean()) return v->get<bool>() ? 1 : 0;
    if (v->is_number_float()) {
        double numero = v->get<double>();
        if (std::floor(numero) == numero) return static_cast<int>(numero);
        error(campo, "Input should be a valid integer, got a number with a fractional part");
        return 0;
    }
    if (v->is_string()) {
        std::string limpio = Texto::recortar(v->get<std::string>());
        static const std::regex patron(R"(^[+-]?\d+$)");
        if (std::regex_match(limpio, patron)) return std::stoi(limpio);
        error(campo, "Input should be a valid integer, unable to parse string as an integer");
        return 0;
    }
    error(campo, "Input should be a valid integer");
    return 0;
}

std::vector<std::string> CuerpoJson::listaTextos(const std::string& campo) {
    const json* v = valor(campo, true);
    if (!v) return {};
    if (!v->is_array()) {
        error(campo, "Input should be a valid list");
        return {};
    }
    std::vector<std::string> resultado;
    for (const auto& elemento : *v) {
        if (!elemento.is_string()) {
            error(campo, "Input should be a valid list of strings");
            return {};
        }
        resultado.push_back(elemento.get<std::string>());
    }
    return resultado;
}

std::string CuerpoJson::literal(const std::string& campo, const std::vector<std::string>& opciones) {
    const json* v = valor(campo, true);
    if (!v) return "";
    if (v->is_string()) {
        std::string resultado = v->get<std::string>();
        for (const auto& opcion : opciones)
            if (opcion == resultado) return resultado;
    }
    std::vector<std::string> citadas;
    for (const auto& opcion : opciones) citadas.push_back("'" + opcion + "'");
    std::string lista = citadas.size() > 1 ? Texto::unir({citadas.begin(), citadas.end() - 1}, ", ") + " or " +
                                                 citadas.back()
                                           : citadas.front();
    error(campo, "Input should be " + lista);
    return "";
}

std::optional<std::string> CuerpoJson::fecha(const std::string& campo, const ValidadorOpcional& validador) {
    const json* v = valor(campo, false);
    if (!v || v->is_null()) return std::nullopt;
    if (!v->is_string() || !fechaValida(v->get<std::string>())) {
        error(campo, "Input should be a valid date in the format YYYY-MM-DD");
        return std::nullopt;
    }
    std::optional<std::string> resultado = v->get<std::string>();
    if (validador) aplicar(campo, [&] { resultado = validador(resultado); });
    return resultado;
}

void CuerpoJson::error(const std::string& campo, const std::string& mensaje) { errores_.push_back({campo, mensaje}); }

void CuerpoJson::verificar() const {
    if (vacio_) throw ErrorValidacion({{"", "Field required"}});
    if (!esObjeto_) throw ErrorValidacion({{"", "Input should be a valid dictionary or object to extract fields from"}});
    if (!errores_.empty()) throw ErrorValidacion(errores_);
}
