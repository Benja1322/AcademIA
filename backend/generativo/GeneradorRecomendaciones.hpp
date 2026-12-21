#ifndef GENERADOR_RECOMENDACIONES_HPP
#define GENERADOR_RECOMENDACIONES_HPP

#include "generativo/ClienteLLM.hpp"

#include <nlohmann/json.hpp>

#include <string>

/// Reescribe con IA generativa las recomendaciones del motor de reglas.
///
/// Las reglas siempre se calculan antes y son el respaldo: si la IA esta
/// deshabilitada, falla o entrega una respuesta no valida, se devuelven ellas.
class GeneradorRecomendaciones {

public:

    GeneradorRecomendaciones();

    explicit GeneradorRecomendaciones(const ConfiguracionLLM& configuracion);

    /// solicitud: datos ya anonimizados que recibio el motor de reglas.
    /// reglas: su respuesta, ya validada. Nunca lanza excepciones por la IA.
    nlohmann::json generar(
        const nlohmann::json& solicitud,
        const nlohmann::json& reglas
    ) const;

    /// Lo unico que sale hacia el proveedor. Se arma por lista permitida:
    /// un campo nuevo en la solicitud no se envia si no se agrega aqui.
    static nlohmann::json datosParaModelo(
        const nlohmann::json& solicitud,
        const nlohmann::json& reglas
    );

    /// Valida el texto del modelo y conserva solo los campos conocidos.
    /// Lanza ErrorLLM si no cumple.
    static nlohmann::json validarSalida(
        const std::string& texto,
        bool audienciaEstudiante,
        const nlohmann::json& reglas
    );

private:

    ConfiguracionLLM configuracion;

};

#endif
