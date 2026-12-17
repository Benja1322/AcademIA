#pragma once

#include <nlohmann/json.hpp>

#include "repositorios/Repositorio.h"

class RolRepositorio : public Repositorio {
public:
    explicit RolRepositorio(BaseDatos db = BaseDatos()) : Repositorio(std::move(db)) {}

    nlohmann::json matrizRolesPermisos() const;
};
