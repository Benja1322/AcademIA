#pragma once

#include <nlohmann/json.hpp>

#include "repositorios/RolRepositorio.h"

class RolService {
public:
    nlohmann::json matrizPermisos() const;

private:
    RolRepositorio repositorio_;
};
