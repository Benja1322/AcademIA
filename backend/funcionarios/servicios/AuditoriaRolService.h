#pragma once

#include <map>
#include <string>

#include <nlohmann/json.hpp>

#include "repositorios/AuditoriaRolRepositorio.h"

// Historial de cambios de la matriz de roles y permisos.
// Valida los filtros de la consulta y delega la lectura.
class AuditoriaRolService {
public:
    static constexpr int LIMITE_POR_DEFECTO = 50;
    static constexpr int LIMITE_MAXIMO = 200;

    // Parametros admitidos (todos opcionales): id_rol, accion,
    // permiso, usuario, desde, hasta, limite, desplazamiento.
    // Cualquier otro, o un valor no valido, lanza ErrorValidacion.
    nlohmann::json consultar(const std::map<std::string, std::string>& parametros) const;

private:
    AuditoriaRolRepositorio repositorio_;
};
