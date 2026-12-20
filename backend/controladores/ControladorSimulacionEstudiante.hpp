#pragma once

#include "../core/IControlador.hpp"

#include <string>

// Controlador POO para:
//   GET /api/simulacion/duracion           (Estudiante y Jefe de Carrera)
//   GET /api/portal-estudiante/dashboard   (Estudiante - KPIs y alertas consolidadas)

class ControladorSimulacionEstudiante final : public IControlador {
public:
    bool puedeManejar(const std::string& ruta) const override;

    boost::beast::http::response<boost::beast::http::string_body> manejar(
        const boost::beast::http::request<boost::beast::http::string_body>& req
    ) override;
};
