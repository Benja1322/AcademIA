#include "ServidorHttp.hpp"

#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <system_error>
#include <thread>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;

ServidorHttp::ServidorHttp(std::string host, unsigned short puerto)
    : host_(std::move(host)), puerto_(puerto) {}

void ServidorHttp::registrarControlador(std::unique_ptr<IControlador> controlador) {
    controladores_.push_back(std::move(controlador));
}

http::response<http::string_body> ServidorHttp::servirArchivoEstatico(const std::string& target) const {
    auto rutaRel = (target == "/" || target.empty()) ? "/index.html" : target;
    if (rutaRel.find("..") != std::string::npos) {
        http::response<http::string_body> r{http::status::forbidden, 11};
        r.set(http::field::content_type, "application/json; charset=utf-8");
        r.body() = R"({"error":"Ruta no permitida"})";
        r.prepare_payload();
        return r;
    }

    std::filesystem::path archivo = std::filesystem::path("frontend") / rutaRel.substr(1);
    std::ifstream in(archivo, std::ios::binary);
    if (!in) {
        http::response<http::string_body> r{http::status::not_found, 11};
        r.set(http::field::content_type, "application/json; charset=utf-8");
        r.body() = R"({"error":"Recurso no encontrado"})";
        r.prepare_payload();
        return r;
    }

    std::ostringstream contenido;
    contenido << in.rdbuf();

    http::response<http::string_body> r{http::status::ok, 11};
    std::string ext = archivo.extension().string();
    if (ext == ".css") r.set(http::field::content_type, "text/css; charset=utf-8");
    else if (ext == ".js") r.set(http::field::content_type, "text/javascript; charset=utf-8");
    else if (ext == ".svg") r.set(http::field::content_type, "image/svg+xml");
    else if (ext == ".png") r.set(http::field::content_type, "image/png");
    else if (ext == ".json") r.set(http::field::content_type, "application/json; charset=utf-8");
    else r.set(http::field::content_type, "text/html; charset=utf-8");

    r.body() = contenido.str();
    r.prepare_payload();
    return r;
}

http::response<http::string_body> ServidorHttp::despachar(const http::request<http::string_body>& req) {
    if (req.method() == http::verb::options) {
        http::response<http::string_body> res{http::status::no_content, req.version()};
        res.set(http::field::access_control_allow_origin, "*");
        res.set(http::field::access_control_allow_methods, "GET, POST, PUT, PATCH, DELETE, OPTIONS");
        res.set(http::field::access_control_allow_headers, "Content-Type, Authorization");
        res.prepare_payload();
        return res;
    }

    std::string target(req.target());
    auto pos = target.find('?');
    std::string rutaBase = pos == std::string::npos ? target : target.substr(0, pos);

    for (const auto& ctrl : controladores_) {
        if (ctrl->puedeManejar(rutaBase)) {
            auto res = ctrl->manejar(req);
            res.set(http::field::access_control_allow_origin, "*");
            res.set(http::field::access_control_allow_methods, "GET, POST, PUT, PATCH, DELETE, OPTIONS");
            res.set(http::field::access_control_allow_headers, "Content-Type, Authorization");
            return res;
        }
    }

    if (req.method() == http::verb::get && rutaBase.rfind("/api/", 0) != 0) {
        return servirArchivoEstatico(rutaBase);
    }

    http::response<http::string_body> notFound{http::status::not_found, req.version()};
    notFound.set(http::field::content_type, "application/json; charset=utf-8");
    notFound.set(http::field::access_control_allow_origin, "*");
    notFound.body() = R"({"error":"Ruta desconocida"})";
    notFound.prepare_payload();
    return notFound;
}

void ServidorHttp::atender(tcp::socket socket) {
    try {
        boost::beast::flat_buffer buffer;
        http::request_parser<http::string_body> parser;
        parser.body_limit(65536);
        http::read(socket, buffer, parser);
        auto response = despachar(parser.get());
        response.keep_alive(false);
        http::write(socket, response);
        boost::system::error_code ec;
        socket.shutdown(tcp::socket::shutdown_both, ec);
    } catch (const std::exception& e) {
        std::cerr << "[HTTP] " << e.what() << "\n";
    }
}

void ServidorHttp::iniciar() {
    asio::io_context ioc;
    tcp::acceptor acceptor(ioc, {asio::ip::make_address(host_), puerto_});
    std::cout << "[AcademIA] Servidor C++ unificado listo en http://" << host_ << ":" << puerto_ << "\n";
    std::cout << "[AcademIA] Inicie desde la carpeta raiz (debe contener frontend/ y .env).\n";

    // Cada conexion se atiende en su propio hilo para que
    // una solicitud lenta o una conexion inactiva
    // no bloquee al resto de los usuarios. Los controladores
    // no comparten estado mutable y cada solicitud abre su
    // propia conexion a PostgreSQL.
    for (;;) {
        tcp::socket socket(ioc);
        acceptor.accept(socket);
        try {
            std::thread(&ServidorHttp::atender, this, std::move(socket)).detach();
        } catch (const std::system_error& e) {
            std::cerr << "[HTTP] No fue posible crear un hilo: " << e.what() << "\n";
        }
    }
}
