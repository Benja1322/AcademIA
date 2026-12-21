#pragma once

#include "../core/IControlador.hpp"

// Edicion de la matriz de roles y permisos.
//
// GET /api/roles/gestion
// PUT /api/roles/{id}/permisos
//
// La consulta GET /api/roles/permisos continua
// a cargo de ControladorFuncionarios.
class ControladorRoles final : public IControlador {
public:
    bool puedeManejar(const std::string& ruta) const override;
    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override;
};
