
#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Catalogo de referencia de roles y permisos de AcademIA.
//
// Base de datos: academia_pruebas.
// Esquema: academia.
//
// Los roles y permisos ya existen en PostgreSQL.
// Este catalogo no ejecuta migraciones ni inserciones.
//
// Durante la ejecucion, los permisos efectivos de cada
// usuario deben consultarse desde la base de datos.

class CatalogoPermisos {

public:

    // Nombres oficiales de los roles.
    static inline const std::string ESTUDIANTE =
        "Estudiante";

    static inline const std::string DOCENTE =
        "Docente";

    static inline const std::string JEFE_CARRERA =
        "Jefe de Carrera";

    static inline const std::string ADMINISTRADOR =
        "Administrador";

    // Identificadores oficiales de los roles.
    static constexpr int ID_ESTUDIANTE = 1;
    static constexpr int ID_DOCENTE = 2;
    static constexpr int ID_JEFE_CARRERA = 3;
    static constexpr int ID_ADMINISTRADOR = 4;

    // Relacion entre identificadores y nombres.
    static const std::map<int, std::string>& idRoles();

    // Catalogo de los 50 permisos.
    static const std::vector<
        std::pair<std::string, std::string>
    >& permisos();

    // Matriz de permisos por rol.
    static const std::map<
        std::string,
        std::set<std::string>
    >& rolPermisos();

    // Verificar existencia de un permiso.
    static bool existePermiso(
        const std::string& codigo
    );

    // Obtener nombre mediante identificador.
    static std::optional<std::string> nombreRol(
        int idRol
    );

    // Obtener identificador mediante nombre.
    static std::optional<int> idRol(
        const std::string& nombre
    );

    // Normalizar el nombre de un rol.
    static std::optional<std::string> rolCanonico(
        const std::string& nombreRol
    );

    // Normalizar una lista de roles.
    static std::vector<std::string> rolesCanonicos(
        const std::vector<std::string>& roles
    );

    // Obtener el modulo de un permiso.
    static std::string moduloDe(
        const std::string& codigo
    );

    // Verificar la consistencia interna del catalogo.
    static void verificarConsistencia();
};
