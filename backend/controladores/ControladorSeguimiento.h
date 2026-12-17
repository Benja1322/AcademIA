#pragma once
#include "../core/IControlador.h"
#include "../core/ConexionBD.h"

class ControladorSeguimiento : public IControlador {
private:
    ConexionBD& db_;

public:
    explicit ControladorSeguimiento(ConexionBD& db) : db_(db) {}

    bool puedeManejar(const std::string& ruta) const override {
        return empiezaCon(ruta, "/api/calificaciones") ||
               empiezaCon(ruta, "/api/historial") ||
               empiezaCon(ruta, "/api/indicadores");
    }

    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override {
        std::string ruta(req.target());
        auto method = req.method();

        // --- CALIFICACIONES ---
        if (empiezaCon(ruta, "/api/calificaciones")) {
            if (method == http::verb::get) {
                return crearRespuestaJson(http::status::ok, {
                    {"modulo", "calificaciones"},
                    {"datos", nlohmann::json::array()}
                });
            }
            if (method == http::verb::post) {
                auto body = nlohmann::json::parse(req.body());
                return crearRespuestaJson(http::status::created, {
                    {"mensaje", "Calificación registrada"},
                    {"recibido", body}
                });
            }
        }

        // --- HISTORIAL CURRICULAR ---
        if (empiezaCon(ruta, "/api/historial") && method == http::verb::get) {
            return crearRespuestaJson(http::status::ok, {
                {"modulo", "historial_curricular"},
                {"datos", nlohmann::json::array()}
            });
        }

        // --- INDICADORES ---
        if (empiezaCon(ruta, "/api/indicadores") && method == http::verb::get) {
            return crearRespuestaJson(http::status::ok, {
                {"modulo", "indicadores"},
                {"resumen", {
                    {"promedio_general", 0.0},
                    {"tasa_aprobacion", 0.0}
                }}
            });
        }

        return crearRespuestaJson(http::status::method_not_allowed, {{"error", "Método no permitido"}});
    }
};
