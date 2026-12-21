#pragma once

#include <functional>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "repositorios/Repositorio.h"

// Solicitud para reemplazar los permisos de un rol.
struct CambioPermisosRol {
    int idRol = 0;
    std::set<std::string> permisos;
    // Version de los permisos que el usuario estaba editando.
    std::string version;
    std::string idUsuario;
    std::string nombreUsuario;
};

class RolRepositorio : public Repositorio {
public:
    explicit RolRepositorio(BaseDatos db = BaseDatos()) : Repositorio(std::move(db)) {}

    nlohmann::json matrizRolesPermisos() const;

    // Recibe el rol, los permisos agregados y los quitados, y lanza
    // una excepcion para cancelar el cambio completo.
    using ValidadorCambio = std::function<void(
        const std::string&, const std::vector<std::string>&, const std::vector<std::string>&)>;

    // Version de los permisos actuales de cada rol, segun su identificador.
    nlohmann::json versionesPermisos() const;

    nlohmann::json reemplazarPermisos(const CambioPermisosRol& cambio, const ValidadorCambio& validar) const;
};
