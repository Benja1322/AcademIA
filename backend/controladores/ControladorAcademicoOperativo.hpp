#pragma once

#include "../core/IControlador.hpp"

#include <string>


class ControladorAcademicoOperativo
    : public IControlador {

public:

    bool puedeManejar(
        const std::string& ruta
    ) const override;


    boost::beast::http::response<
        boost::beast::http::string_body
    > manejar(
        const boost::beast::http::request<
            boost::beast::http::string_body
        >& req
    ) override;

};