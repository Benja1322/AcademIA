#pragma once
#include "../core/IControlador.h"
#include "../core/ConexionBD.h"

class ControladorAuth : public IControlador {
private:
    ConexionBD& db_;

public:
    explicit ControladorAuth(ConexionBD& db) : db_(db) {}

    bool puedeManejar(const std::string& ruta) const override {
        return empiezaCon(ruta, "/api/auth") || empiezaCon(ruta, "/api/estudiantes");
    }

    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override {
        std::string ruta(req.target());
        auto method = req.method();

        if (ruta == "/api/auth/login" && method == http::verb::post) {
            auto body = nlohmann::json::parse(req.body());
            // TODO: Conectar con la lógica de verificación de credenciales de AcademIATEST
            return crearRespuestaJson(http::status::ok, {
                {"mensaje", "Endpoint de login listo para enlazar con ConexionBD"},
                {"usuario", body.value("correo", "")}
            });
        }

        if (ruta == "/api/auth/registro" && method == http::verb::post) {
            auto body = nlohmann::json::parse(req.body());
            // TODO: Conectar con inserción de Estudiante en PostgreSQL
            return crearRespuestaJson(http::status::created, {
                {"mensaje", "Registro recibido"},
                {"recibido", body}
            });
        }

        if (empiezaCon(ruta, "/api/estudiantes") && method == http::verb::get) {
            return crearRespuestaJson(http::status::ok, {
                {"modulo", "estudiantes"},
                {"datos", nlohmann::json::array()}
            });
        }

        return crearRespuestaJson(http::status::method_not_allowed, {{"error", "Método no permitido"}});
    }
};
