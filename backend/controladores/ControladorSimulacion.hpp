#pragma once

#include "../core/IControlador.hpp"

// Simulacion curricular y de progresion.
//
// GET  /api/simulacion/{rut}/malla
// POST /api/simulacion/{rut}/proyeccion
//      { "max_creditos"?: entero, "escenario"?: texto }
//
// Requiere el permiso simulacion:ver
// (sql/academico_simulacion.sql). El estudiante solo accede a
// su propia malla, el jefe a su carrera y el Administrador a
// todas. No guarda resultados.
class ControladorSimulacion final : public IControlador {
public:
    bool puedeManejar(const std::string& ruta) const override;

    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override;
};
