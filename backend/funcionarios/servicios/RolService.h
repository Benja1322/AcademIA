#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "modelos/Usuario.h"
#include "repositorios/RolRepositorio.h"

class RolService {
public:
    nlohmann::json matrizPermisos() const;

    // Matriz con la version y las restricciones de cada rol.
    nlohmann::json matrizEditable() const;

    nlohmann::json actualizarPermisos(int idRol, const std::vector<std::string>& permisos,
                                      const std::string& version, const Usuario& actor) const;

private:
    RolRepositorio repositorio_;
};
