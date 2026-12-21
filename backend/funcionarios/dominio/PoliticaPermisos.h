#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>

// Reglas que se aplican al editar la matriz de roles y permisos.
//
// CatalogoPermisos conserva la matriz de referencia del sistema
// (50 permisos y 118 asignaciones) y no se modifica. Los permisos
// posteriores se registran en PostgreSQL mediante migraciones SQL
// y se declaran en esta clase.

class PoliticaPermisos {

public:

    // Permiso para editar la matriz (sql/academico_rbac.sql).
    static inline const std::string GESTIONAR_ROLES =
        "roles:gestionar";

    // Simulacion curricular (sql/academico_simulacion.sql).
    static inline const std::string VER_SIMULACION =
        "simulacion:ver";

    // Permisos que no se pueden quitar a un rol.
    static const std::set<std::string>& obligatorios(
        const std::string& rol
    );

    // Motivo por el que un rol no puede recibir un permiso.
    // Devuelve std::nullopt cuando la asignacion es valida.
    static std::optional<std::string> motivoRechazo(
        const std::string& rol,
        const std::string& codigo
    );

    // Validar solamente lo que cambia, para no bloquear la
    // edicion por asignaciones registradas con anterioridad.
    static void validarCambio(
        const std::string& rol,
        const std::vector<std::string>& agregados,
        const std::vector<std::string>& quitados
    );
};
