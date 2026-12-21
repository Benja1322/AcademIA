#ifndef CLIENTE_LLM_HPP
#define CLIENTE_LLM_HPP

#include "generativo/ConfiguracionLLM.hpp"
#include "generativo/ProveedorLLM.hpp"

#include <memory>
#include <string>

/// Comunicacion HTTP con el proveedor: tiempo maximo, reintentos y limites.
class ClienteLLM {

public:

    /// Valida la configuracion; lanza ErrorLLM si no es utilizable.
    explicit ClienteLLM(const ConfiguracionLLM& configuracion);

    /// Devuelve el texto generado o lanza ErrorLLM.
    std::string generar(const PeticionLLM& peticion) const;

private:

    ConfiguracionLLM configuracion;
    std::unique_ptr<ProveedorLLM> proveedor;

};

#endif
