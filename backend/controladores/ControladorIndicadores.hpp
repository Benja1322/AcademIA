#pragma once

#include "../core/IControlador.hpp"

// Indicadores de los paneles de administracion y jefatura.
//
// GET /api/indicadores/institucional[?id_carrera=N]
//     Administrador.
// GET /api/indicadores/carrera[?id_carrera=N]
//     Jefe de Carrera, solo con sus carreras.
//
// Ambos devuelven la misma estructura y requieren el permiso
// existente reportes:ver.
class ControladorIndicadores final : public IControlador {
public:
    bool puedeManejar(const std::string& ruta) const override;

    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override;
};
