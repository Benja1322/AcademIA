#pragma once

#include "dominio/Permisos.h"
#include "modelos/Persona.h"

class EstudianteCuenta final : public Persona {
public:
    static inline const std::string TIPO = "estudiante";

    using Persona::Persona;

    static bool admite(const std::string& nombreRol) { return nombreRol == CatalogoPermisos::ESTUDIANTE; }

    std::string tipo() const override { return TIPO; }
    bool admiteRol(const std::string& nombreRol) const override { return admite(nombreRol); }
};
