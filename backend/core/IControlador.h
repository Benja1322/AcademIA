#pragma once
#include <boost/beast/http.hpp>
#include <nlohmann/json.hpp>
#include <string>

namespace http = boost::beast::http;

class IControlador {
public:
    virtual ~IControlador() = default;

    // Retorna true si la ruta pertenece a este controlador
    virtual bool puedeManejar(const std::string& ruta) const = 0;

    // Procesa la solicitud y devuelve la respuesta HTTP
    virtual http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) = 0;

protected:
    static bool empiezaCon(const std::string& texto, const std::string& prefijo) {
        return texto.rfind(prefijo, 0) == 0;
    }

    static http::response<http::string_body> crearRespuestaJson(
        http::status status,
        const nlohmann::json& cuerpo,
        unsigned version = 11) {
        http::response<http::string_body> res{status, version};
        res.set(http::field::content_type, "application/json; charset=utf-8");
        res.set(http::field::access_control_allow_origin, "*");
        res.set(http::field::access_control_allow_methods, "GET, POST, PUT, DELETE, OPTIONS");
        res.set(http::field::access_control_allow_headers, "Content-Type, Authorization");
        res.body() = cuerpo.dump();
        res.prepare_payload();
        return res;
    }
};
