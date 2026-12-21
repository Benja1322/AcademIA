#ifndef CONFIGURACION_LLM_HPP
#define CONFIGURACION_LLM_HPP

#include <stdexcept>
#include <string>

/// Cualquier fallo del uso de la IA generativa.
/// Nunca llega al usuario: quien la captura recurre a las reglas.
class ErrorLLM : public std::runtime_error {

public:

    using std::runtime_error::runtime_error;

};

/// Configuracion leida del entorno (.env). La clave no tiene valor por defecto
/// y nunca se escribe en los registros.
struct ConfiguracionLLM {

    bool habilitado = false;

    /// "openai" (y compatibles), "anthropic" o "gemini".
    std::string proveedor;

    std::string claveApi;

    std::string modelo;

    /// Vacia: direccion oficial del proveedor.
    std::string urlBase;

    /// Tiempo total disponible, incluidos los reintentos.
    int timeoutMs = 20000;

    /// Reintentos ante fallos transitorios (0 a 3).
    int reintentos = 1;

    static ConfiguracionLLM desdeEntorno();

    /// Lanza ErrorLLM si la configuracion es incompleta o insegura.
    void validar() const;

    /// Estado para el registro de inicio. Nunca incluye la clave.
    std::string resumen() const;

};

#endif
