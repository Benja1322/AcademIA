#include "Servidor.h"
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <iostream>
#include <thread>

namespace beast = boost::beast;
namespace net = boost::asio;
using tcp = net::ip::tcp;

Servidor::Servidor(std::string direccion, unsigned short puerto)
    : direccion_(std::move(direccion)), puerto_(puerto) {}

void Servidor::registrarControlador(std::unique_ptr<IControlador> controlador) {
    controladores_.push_back(std::move(controlador));
}

http::response<http::string_body> Servidor::despachar(
    const http::request<http::string_body>& req) {
    // Soporte preflight CORS
    if (req.method() == http::verb::options) {
        http::response<http::string_body> res{http::status::no_content, req.version()};
        res.set(http::field::access_control_allow_origin, "*");
        res.set(http::field::access_control_allow_methods, "GET, POST, PUT, DELETE, OPTIONS");
        res.set(http::field::access_control_allow_headers, "Content-Type, Authorization");
        res.prepare_payload();
        return res;
    }

    std::string ruta(req.target());
    auto posQuery = ruta.find('?');
    std::string rutaBase = (posQuery != std::string::npos) ? ruta.substr(0, posQuery) : ruta;

    try {
        for (const auto& ctrl : controladores_) {
            if (ctrl->puedeManejar(rutaBase)) {
                return ctrl->manejar(req);
            }
        }
    } catch (const nlohmann::json::exception& e) {
        http::response<http::string_body> res{http::status::bad_request, req.version()};
        res.set(http::field::content_type, "application/json; charset=utf-8");
        res.set(http::field::access_control_allow_origin, "*");
        res.body() = nlohmann::json{{"error", "JSON inválido"}, {"detalle", e.what()}}.dump();
        res.prepare_payload();
        return res;
    } catch (const std::exception& e) {
        http::response<http::string_body> res{http::status::internal_server_error, req.version()};
        res.set(http::field::content_type, "application/json; charset=utf-8");
        res.set(http::field::access_control_allow_origin, "*");
        res.body() = nlohmann::json{{"error", "Error interno del servidor"}, {"detalle", e.what()}}.dump();
        res.prepare_payload();
        return res;
    }

    http::response<http::string_body> notFound{http::status::not_found, req.version()};
    notFound.set(http::field::content_type, "application/json; charset=utf-8");
    notFound.set(http::field::access_control_allow_origin, "*");
    notFound.body() = nlohmann::json{{"error", "Ruta no encontrada"}, {"ruta", rutaBase}}.dump();
    notFound.prepare_payload();
    return notFound;
}

void Servidor::manejarSesion(tcp::socket socket) {
    beast::flat_buffer buffer;
    beast::error_code ec;

    for (;;) {
        http::request<http::string_body> req;
        http::read(socket, buffer, req, ec);
        if (ec == http::error::end_of_stream) break;
        if (ec) {
            std::cerr << "[Servidor] Error lectura: " << ec.message() << "\n";
            break;
        }

        auto res = despachar(req);
        res.keep_alive(req.keep_alive());
        http::write(socket, res, ec);

        if (ec || !res.keep_alive()) break;
    }
    socket.shutdown(tcp::socket::shutdown_send, ec);
}

void Servidor::iniciar() {
    net::io_context ioc{1};
    tcp::acceptor acceptor{ioc, {net::ip::make_address(direccion_), puerto_}};
    std::cout << "[AcademIA] Servidor escuchando en http://" << direccion_ << ":" << puerto_ << "\n";

    for (;;) {
        tcp::socket socket{ioc};
        acceptor.accept(socket);
        std::thread(&Servidor::manejarSesion, this, std::move(socket)).detach();
    }
}
