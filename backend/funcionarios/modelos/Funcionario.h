#pragma once

#include "dominio/Permisos.h"
#include "modelos/Persona.h"

class Funcionario final : public Persona {
public:
    static inline const std::string TIPO = "funcionario";

    explicit Funcionario(Datos datos, std::optional<std::string> fechaIngreso = std::nullopt)
        : Persona(std::move(datos)), fechaIngreso_(std::move(fechaIngreso)) {}

    static bool admite(const std::string& nombreRol) { return nombreRol != CatalogoPermisos::ESTUDIANTE; }

    std::string tipo() const override { return TIPO; }
    bool admiteRol(const std::string& nombreRol) const override { return admite(nombreRol); }

    const std::optional<std::string>& fechaIngreso() const { return fechaIngreso_; }

private:
    std::optional<std::string> fechaIngreso_;
};
