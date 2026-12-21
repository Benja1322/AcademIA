#ifndef PROVEEDOR_LLM_HPP
#define PROVEEDOR_LLM_HPP

#include "generativo/ConfiguracionLLM.hpp"

#include <nlohmann/json.hpp>

#include <memory>
#include <string>
#include <vector>

/// Lo que se le pide al modelo, sin detalles de ningun proveedor.
struct PeticionLLM {

    std::string instrucciones;
    std::string contenido;
    nlohmann::json esquema;

};

/// Solicitud HTTP ya traducida al formato de un proveedor.
struct SolicitudLLM {

    std::string url;
    std::vector<std::string> cabeceras;
    nlohmann::json cuerpo;

};

/// Estrategia: traduce entre AcademIA y la API de un proveedor.
/// Para agregar otro: heredar de esta clase y registrarlo en crear().
class ProveedorLLM {

public:

    explicit ProveedorLLM(ConfiguracionLLM configuracion);

    virtual ~ProveedorLLM() = default;

    virtual SolicitudLLM construir(const PeticionLLM& peticion) const = 0;

    /// Texto generado. Lanza ErrorLLM si la respuesta esta incompleta o rechazada.
    virtual std::string extraerTexto(const nlohmann::json& respuesta) const = 0;

    static std::unique_ptr<ProveedorLLM> crear(const ConfiguracionLLM& configuracion);

protected:

    std::string url(const std::string& porDefecto, const std::string& ruta) const;

    ConfiguracionLLM configuracion;

};

/// API de OpenAI y servicios compatibles (POST /chat/completions).
class ProveedorOpenAI : public ProveedorLLM {

public:

    using ProveedorLLM::ProveedorLLM;

    SolicitudLLM construir(const PeticionLLM& peticion) const override;
    std::string extraerTexto(const nlohmann::json& respuesta) const override;

};

/// API de Anthropic (POST /v1/messages).
class ProveedorAnthropic : public ProveedorLLM {

public:

    using ProveedorLLM::ProveedorLLM;

    SolicitudLLM construir(const PeticionLLM& peticion) const override;
    std::string extraerTexto(const nlohmann::json& respuesta) const override;

};

/// API de Gemini (POST /models/{modelo}:generateContent).
class ProveedorGemini : public ProveedorLLM {

public:

    using ProveedorLLM::ProveedorLLM;

    SolicitudLLM construir(const PeticionLLM& peticion) const override;
    std::string extraerTexto(const nlohmann::json& respuesta) const override;

};

#endif
