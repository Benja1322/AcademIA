#include "generativo/ProveedorLLM.hpp"

#include <utility>

using Json = nlohmann::json;

namespace {

bool empiezaCon(const std::string& texto, const std::string& prefijo) {

    return texto.rfind(prefijo, 0) == 0;

}

}

// ==================================================
// BASE
// ==================================================

ProveedorLLM::ProveedorLLM(ConfiguracionLLM configuracion)
    : configuracion(std::move(configuracion)) {}

std::string ProveedorLLM::url(const std::string& porDefecto, const std::string& ruta) const {

    return (configuracion.urlBase.empty() ? porDefecto : configuracion.urlBase) + ruta;

}

std::unique_ptr<ProveedorLLM> ProveedorLLM::crear(const ConfiguracionLLM& configuracion) {

    if (configuracion.proveedor == "openai") {
        return std::make_unique<ProveedorOpenAI>(configuracion);
    }

    if (configuracion.proveedor == "anthropic") {
        return std::make_unique<ProveedorAnthropic>(configuracion);
    }

    if (configuracion.proveedor == "gemini") {
        return std::make_unique<ProveedorGemini>(configuracion);
    }

    throw ErrorLLM("LLM_PROVEEDOR debe ser openai, anthropic o gemini.");

}

// ==================================================
// OPENAI Y COMPATIBLES
// ==================================================

SolicitudLLM ProveedorOpenAI::construir(const PeticionLLM& peticion) const {

    SolicitudLLM s;

    s.url = url("https://api.openai.com/v1", "/chat/completions");

    // Los servidores locales pueden no exigir clave.
    if (!configuracion.claveApi.empty()) {
        s.cabeceras.push_back("Authorization: Bearer " + configuracion.claveApi);
    }

    // json_object es el formato que admiten casi todos los servicios compatibles;
    // el esquema viaja en las instrucciones y la respuesta se valida igualmente.
    s.cuerpo = {
        {"model", configuracion.modelo},
        {"messages", Json::array({
            {
                {"role", "system"},
                {"content", peticion.instrucciones + "\nEsquema JSON de la respuesta: " + peticion.esquema.dump()}
            },
            {{"role", "user"}, {"content", peticion.contenido}}
        })},
        {"response_format", {{"type", "json_object"}}}
    };

    return s;

}

std::string ProveedorOpenAI::extraerTexto(const Json& respuesta) const {

    const auto& opcion = respuesta.at("choices").at(0);

    if (opcion.value("finish_reason", Json("stop")) != "stop") {
        throw ErrorLLM("El modelo no completo la respuesta.");
    }

    return opcion.at("message").at("content").get<std::string>();

}

// ==================================================
// ANTHROPIC
// ==================================================

SolicitudLLM ProveedorAnthropic::construir(const PeticionLLM& peticion) const {

    const std::string& modelo = configuracion.modelo;

    SolicitudLLM s;

    s.url = url("https://api.anthropic.com", "/v1/messages");

    s.cabeceras = {
        "x-api-key: " + configuracion.claveApi,
        "anthropic-version: 2026-10-21"
    };

    s.cuerpo = {
        {"model", modelo},
        {"max_tokens", 16000},
        {"system", peticion.instrucciones},
        {"messages", Json::array({
            {{"role", "user"}, {"content", peticion.contenido}}
        })},
        {"output_config", {
            {"format", {{"type", "json_schema"}, {"schema", peticion.esquema}}}
        }}
    };

    // Los modelos 4.5 no admiten el nivel de esfuerzo.
    if (modelo.find("-4-5") == std::string::npos) {
        s.cuerpo["output_config"]["effort"] = "low";
    }

    // Si los filtros del modelo rechazan la solicitud, Anthropic la repite
    // con otro modelo dentro de la misma llamada.
    if (empiezaCon(modelo, "claude-opus-5") ||
        empiezaCon(modelo, "claude-fable-5") ||
        empiezaCon(modelo, "claude-sonnet-5-5")) {

        s.cabeceras.push_back("anthropic-beta: server-side-fallback-2026-07-01");
        s.cuerpo["fallbacks"] = "default";

    }

    return s;

}

std::string ProveedorAnthropic::extraerTexto(const Json& respuesta) const {

    if (respuesta.at("stop_reason") != "end_turn") {
        throw ErrorLLM("El modelo no completo la respuesta.");
    }

    std::string texto;

    for (const auto& bloque : respuesta.at("content")) {

        if (bloque.at("type") == "text") {
            texto += bloque.at("text").get<std::string>();
        }

    }

    return texto;

}

// ==================================================
// GEMINI
// ==================================================

SolicitudLLM ProveedorGemini::construir(const PeticionLLM& peticion) const {

    SolicitudLLM s;

    s.url = url(
        "https://generativelanguage.googleapis.com/v1beta",
        "/models/" + configuracion.modelo + ":generateContent"
    );

    s.cabeceras = {"x-goog-api-key: " + configuracion.claveApi};

    s.cuerpo = {
        {"systemInstruction", {
            {"parts", Json::array({
                {{"text", peticion.instrucciones + "\nEsquema JSON de la respuesta: " + peticion.esquema.dump()}}
            })}
        }},
        {"contents", Json::array({
            {
                {"role", "user"},
                {"parts", Json::array({{{"text", peticion.contenido}}})}
            }
        })},
        {"generationConfig", {{"responseMimeType", "application/json"}}}
    };

    return s;

}

std::string ProveedorGemini::extraerTexto(const Json& respuesta) const {

    const auto& candidato = respuesta.at("candidates").at(0);

    if (candidato.value("finishReason", Json("STOP")) != "STOP") {
        throw ErrorLLM("El modelo no completo la respuesta.");
    }

    std::string texto;

    for (const auto& parte : candidato.at("content").at("parts")) {

        // Las partes de razonamiento no son la respuesta.
        if (parte.contains("text") && parte.value("thought", Json(false)) != true) {
            texto += parte.at("text").get<std::string>();
        }

    }

    return texto;

}
