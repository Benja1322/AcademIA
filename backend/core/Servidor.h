#pragma once
#include "IControlador.h"
#include <boost/asio/ip/tcp.hpp>
#include <memory>
#include <vector>
#include <string>

class Servidor {
private:
    std::string direccion_;
    unsigned short puerto_;
    std::vector<std::unique_ptr<IControlador>> controladores_;

    void manejarSesion(boost::asio::ip::tcp::socket socket);
    http::response<http::string_body> despachar(
        const http::request<http::string_body>& req);

public:
    Servidor(std::string direccion, unsigned short puerto);
    void registrarControlador(std::unique_ptr<IControlador> controlador);
    void iniciar();
};
