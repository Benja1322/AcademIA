#pragma once

#include <string>
#include <stdexcept>

#include <nlohmann/json.hpp>


// Excepcion asociada a la comunicacion con FastAPI.
class ErrorClientePredictivo : public std::runtime_error {

public:

    explicit ErrorClientePredictivo(
        const std::string& mensaje
    ) : std::runtime_error(mensaje) {}

};


// Cliente HTTP interno del servicio predictivo.
class ClientePredictivo {

public:

    ClientePredictivo();

    // Verificar disponibilidad del servicio.
    nlohmann::json salud() const;

    // Consultar informacion del modelo.
    nlohmann::json modelo() const;

    // Solicitar una prediccion.
    nlohmann::json predecir(
        const nlohmann::json& datos
    ) const;

    // Solicitar recomendaciones academicas.
    nlohmann::json recomendar(
        const nlohmann::json& datos
    ) const;


private:

    std::string urlBase;

    std::string claveApi;

    long timeoutMs;


    // Ejecutar una solicitud HTTP interna.
    nlohmann::json solicitar(
        const std::string& metodo,
        const std::string& ruta,
        bool requiereAutenticacion,
        const nlohmann::json* datos = nullptr
    ) const;

};