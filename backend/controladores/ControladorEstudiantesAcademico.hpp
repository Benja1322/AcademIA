#pragma once

#include "../core/IControlador.hpp"

// Encapsula los endpoints de Estudiantes, Facultades, Carreras, Planes, Asignaturas, Malla y Ficha de AcademIATEST.
class ControladorEstudiantesAcademico final : public IControlador {
public:
    bool puedeManejar(const std::string& ruta) const override;
    http::response<http::string_body> manejar(
        const http::request<http::string_body>& req) override;
};
