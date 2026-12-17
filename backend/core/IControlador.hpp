#pragma once

#include <boost/beast/http.hpp>
#include <string>

namespace http = boost::beast::http;

// Interfaz base para todos los controladores HTTP modulares de AcademIA.
class IControlador {
public:
    virtual ~IControlador() = default;

    // Retorna true si la ruta (sin query string) corresponde a este controlador.
    virtual bool puedeManejar(const std::string& ruta) const = 0;

    // Procesa la solicitud HTTP y retorna la respuesta serializada.
    virtual http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) = 0;

protected:
    static bool empiezaCon(const std::string& texto, const std::string& prefijo) {
        return texto.rfind(prefijo, 0) == 0;
    }

    static std::string rutaSinQuery(const http::request<http::string_body>& req) {
        std::string target(req.target());
        auto pos = target.find('?');
        return pos == std::string::npos ? target : target.substr(0, pos);
    }

    static void aplicarCors(http::response<http::string_body>& res) {
        res.set(http::field::access_control_allow_origin, "*");
        res.set(http::field::access_control_allow_methods, "GET, POST, PUT, PATCH, DELETE, OPTIONS");
        res.set(http::field::access_control_allow_headers, "Content-Type, Authorization");
    }
};
