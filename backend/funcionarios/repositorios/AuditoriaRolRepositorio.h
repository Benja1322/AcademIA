#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "repositorios/Repositorio.h"

// Filtros del historial de cambios de permisos. Los valores
// ya vienen validados por AuditoriaRolService.
struct FiltroAuditoriaRol {
    std::optional<int> idRol;
    // "Agregado" o "Quitado".
    std::optional<std::string> accion;
    // Codigo exacto del permiso, por ejemplo "reportes:ver".
    std::optional<std::string> permiso;
    // Parte del nombre de la cuenta que hizo el cambio.
    std::optional<std::string> usuario;
    // Fechas "AAAA-MM-DD", ambas incluidas.
    std::optional<std::string> desde;
    std::optional<std::string> hasta;
    int limite = 50;
    int desplazamiento = 0;
};

// Lectura de academia.auditoria_rol_permiso (sql/academico_rbac.sql).
// Solo consulta: los registros los escribe RolRepositorio.
class AuditoriaRolRepositorio : public Repositorio {
public:
    explicit AuditoriaRolRepositorio(BaseDatos db = BaseDatos()) : Repositorio(std::move(db)) {}

    // Si la tabla no existe (migracion pendiente), "disponible"
    // es false y la lista viene vacia: nunca lanza por eso.
    nlohmann::json consultar(const FiltroAuditoriaRol& filtro) const;
};
