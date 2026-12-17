#pragma once

#include "IControlador.hpp"
#include <boost/asio/ip/tcp.hpp>
#include <memory>
#include <string>
#include <vector>

class ServidorHttp {
public:
    ServidorHttp(std::string host, unsigned short puerto);

    void registrarControlador(std::unique_ptr<IControlador> controlador);
    void iniciar();

private:
    http::response<http::string_body> despachar(const http::request<http::string_body>& req);
    void atender(boost::asio::ip::tcp::socket socket);
    http::response<http::string_body> servirArchivoEstatico(const std::string& ruta) const;

    std::string host_;
    unsigned short puerto_;
    std::vector<std::unique_ptr<IControlador>> controladores_;
};
