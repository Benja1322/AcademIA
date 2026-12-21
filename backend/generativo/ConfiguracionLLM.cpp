#include "generativo/ConfiguracionLLM.hpp"

#include "config/Entorno.h"

#include <algorithm>
#include <cctype>

namespace {

std::string minusculas(std::string texto) {

    std::transform(texto.begin(), texto.end(), texto.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    return texto;

}

bool empiezaCon(const std::string& texto, const std::string& prefijo) {

    return texto.rfind(prefijo, 0) == 0;

}

/// HTTP sin cifrar solo se admite hacia el mismo equipo (modelos locales).
bool urlSegura(const std::string& url) {

    if (url.find_first_of(" \t\r\n@") != std::string::npos) {
        return false;
    }

    if (empiezaCon(url, "https://")) {
        return url.size() > 8;
    }

    for (const std::string local : {"http://127.0.0.1", "http://localhost"}) {

        if (empiezaCon(url, local) &&
            (url.size() == local.size() || url[local.size()] == ':' || url[local.size()] == '/')) {
            return true;
        }

    }

    return false;

}

}

ConfiguracionLLM ConfiguracionLLM::desdeEntorno() {

    ConfiguracionLLM c;

    const std::string habilitado = minusculas(Entorno::obtener("LLM_HABILITADO", "false"));

    c.habilitado = habilitado == "true" || habilitado == "1";

    if (!c.habilitado) {
        return c;
    }

    c.proveedor = minusculas(Entorno::obtener("LLM_PROVEEDOR"));
    c.claveApi = Entorno::obtener("LLM_API_KEY");
    c.modelo = Entorno::obtener("LLM_MODELO");
    c.urlBase = Entorno::obtener("LLM_URL");
    c.timeoutMs = Entorno::obtenerEntero("LLM_TIMEOUT_MS", 20000);
    c.reintentos = Entorno::obtenerEntero("LLM_REINTENTOS", 1);

    while (!c.urlBase.empty() && c.urlBase.back() == '/') {
        c.urlBase.pop_back();
    }

    if (c.proveedor == "anthropic" && c.modelo.empty()) {
        c.modelo = "claude-opus-5-5";
    }

    return c;

}

std::string ConfiguracionLLM::resumen() const {

    if (!habilitado) {
        return "IA generativa deshabilitada (LLM_HABILITADO=false): "
               "las recomendaciones usan las reglas.";
    }

    try {

        validar();

    } catch (const ErrorLLM& error) {

        return std::string("IA generativa habilitada pero mal configurada (") +
               error.what() + "): las recomendaciones usaran las reglas.";
    }

    return "IA generativa habilitada: proveedor " +
           proveedor +
           ", modelo " + modelo +
           ", tiempo maximo " + std::to_string(timeoutMs) + " ms, " +
           std::to_string(reintentos) + " reintento(s). "
           "Si falla, se usan las reglas.";

}

void ConfiguracionLLM::validar() const {

    // Mismo criterio que ProveedorLLM::crear(), para detectarlo antes.
    if (proveedor != "openai" && proveedor != "anthropic" && proveedor != "gemini") {
        throw ErrorLLM("LLM_PROVEEDOR debe ser openai, anthropic o gemini.");
    }

    if (modelo.empty()) {
        throw ErrorLLM("Falta LLM_MODELO.");
    }

    const bool modeloValido = std::all_of(modelo.begin(), modelo.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == ':' || c == '/';
    });

    if (!modeloValido || modelo.size() > 120) {
        throw ErrorLLM("LLM_MODELO contiene caracteres no permitidos.");
    }

    if (claveApi.empty() && !empiezaCon(urlBase, "http://")) {
        throw ErrorLLM("Falta LLM_API_KEY.");
    }

    if (claveApi.find_first_of("\r\n") != std::string::npos) {
        throw ErrorLLM("LLM_API_KEY no es valida.");
    }

    if (!urlBase.empty() && !urlSegura(urlBase)) {
        throw ErrorLLM("LLM_URL debe usar HTTPS (HTTP solo hacia este mismo equipo).");
    }

    if (timeoutMs < 1000 || timeoutMs > 60000) {
        throw ErrorLLM("LLM_TIMEOUT_MS debe estar entre 1000 y 60000.");
    }

    if (reintentos < 0 || reintentos > 3) {
        throw ErrorLLM("LLM_REINTENTOS debe estar entre 0 y 3.");
    }

}
