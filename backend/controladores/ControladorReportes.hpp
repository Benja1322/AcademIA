#pragma once

#include "../core/IControlador.hpp"

#include <string>


// Reportes academicos (solo lectura):
//
//   GET /api/reportes/resumen[?id_periodo=N]  personal academico
//   GET /api/reportes/cursos/{id}             personal academico
//   GET /api/reportes/mi-reporte              estudiante

class ControladorReportes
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
