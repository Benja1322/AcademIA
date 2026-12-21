#pragma once

#include "../core/IControlador.hpp"

#include <string>

// Controlador POO para el portal docente e indicadores de riesgo:
//   GET /api/portal-docente/dashboard                     (Docente)
//   GET /api/portal-docente/indicadores[?id_periodo=&id_curso=]
//                                                         (Docente, Jefe de Carrera, Administrador)

class ControladorPortalDocente final : public IControlador {
public:
    bool puedeManejar(const std::string& ruta) const override;

    boost::beast::http::response<boost::beast::http::string_body> manejar(
        const boost::beast::http::request<boost::beast::http::string_body>& req
    ) override;
};
