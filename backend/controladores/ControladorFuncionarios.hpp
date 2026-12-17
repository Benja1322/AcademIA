#pragma once

#include "../core/IControlador.hpp"
#include <nlohmann/json.hpp>

class ControladorFuncionarios final : public IControlador {
public:
    bool puedeManejar(const std::string& ruta) const override;
    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override;

private:
    static http::response<http::string_body> responderJson(
        http::status estado, const nlohmann::json& cuerpo, unsigned version = 11);
    static std::string decodificarUrl(const std::string& texto);
};
