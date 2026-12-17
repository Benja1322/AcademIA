#pragma once
#include "../core/IControlador.h"
#include "../core/ConexionBD.h"

class ControladorOperativo : public IControlador {
private:
    ConexionBD& db_;

public:
    explicit ControladorOperativo(ConexionBD& db) : db_(db) {}

    bool puedeManejar(const std::string& ruta) const override {
        return empiezaCon(ruta, "/api/periodos") ||
               empiezaCon(ruta, "/api/cursos") ||
               empiezaCon(ruta, "/api/inscripciones") ||
               empiezaCon(ruta, "/api/asistencia");
    }

    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override {
        std::string ruta(req.target());
        auto method = req.method();

        // --- PERÍODOS ---
        if (empiezaCon(ruta, "/api/periodos")) {
            if (method == http::verb::get) {
                return crearRespuestaJson(http::status::ok, {
                    {"modulo", "periodos"},
                    {"datos", nlohmann::json::array()}
                });
            }
            if (method == http::verb::post) {
                auto body = nlohmann::json::parse(req.body());
                return crearRespuestaJson(http::status::created, {
                    {"mensaje", "Período creado"},
                    {"recibido", body}
                });
            }
        }

        // --- CURSOS ---
        if (empiezaCon(ruta, "/api/cursos")) {
            if (method == http::verb::get) {
                return crearRespuestaJson(http::status::ok, {
                    {"modulo", "cursos"},
                    {"datos", nlohmann::json::array()}
                });
            }
            if (method == http::verb::post) {
                auto body = nlohmann::json::parse(req.body());
                return crearRespuestaJson(http::status::created, {
                    {"mensaje", "Curso registrado"},
                    {"recibido", body}
                });
            }
        }

        // --- INSCRIPCIONES ---
        if (empiezaCon(ruta, "/api/inscripciones")) {
            if (method == http::verb::get) {
                return crearRespuestaJson(http::status::ok, {
                    {"modulo", "inscripciones"},
                    {"datos", nlohmann::json::array()}
                });
            }
            if (method == http::verb::post) {
                auto body = nlohmann::json::parse(req.body());
                return crearRespuestaJson(http::status::created, {
                    {"mensaje", "Inscripción registrada"},
                    {"recibido", body}
                });
            }
        }

        // --- ASISTENCIA ---
        if (empiezaCon(ruta, "/api/asistencia")) {
            if (method == http::verb::get) {
                return crearRespuestaJson(http::status::ok, {
                    {"modulo", "asistencia"},
                    {"datos", nlohmann::json::array()}
                });
            }
            if (method == http::verb::post) {
                auto body = nlohmann::json::parse(req.body());
                return crearRespuestaJson(http::status::created, {
                    {"mensaje", "Asistencia registrada"},
                    {"recibido", body}
                });
            }
        }

        return crearRespuestaJson(http::status::method_not_allowed, {{"error", "Método no permitido"}});
    }
};
