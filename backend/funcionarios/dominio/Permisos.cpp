
#include "dominio/Permisos.h"

#include <algorithm>
#include <stdexcept>

#include "util/Texto.h"

// Identificadores de los roles.
const std::map<int, std::string>& CatalogoPermisos::idRoles() {

    static const std::map<int, std::string> roles = {
        {1, ESTUDIANTE},
        {2, DOCENTE},
        {3, JEFE_CARRERA},
        {4, ADMINISTRADOR},
    };

    return roles;
}

// Catalogo de permisos del sistema.
const std::vector<std::pair<std::string, std::string>>&
CatalogoPermisos::permisos() {

    static const std::vector<std::pair<std::string, std::string>>
    catalogo = {

        // Dashboard
        {"dashboard:academico", "Ver dashboard academico"},
        {"dashboard:estudiante", "Ver dashboard del estudiante"},

        // Perfil
        {"perfil:ver", "Ver perfil propio"},

        // Usuarios
        {"usuarios:ver", "Listar usuarios"},
        {"usuarios:crear", "Crear usuarios"},
        {"usuarios:editar", "Editar usuarios"},
        {"usuarios:cambiar_estado", "Cambiar estado de usuarios"},
        {"usuarios:eliminar", "Eliminar usuarios"},
        {"usuarios:asignar_admin", "Asignar o quitar rol Administrador"},
        {"usuarios:restablecer_contrasena", "Restablecer contrasena"},

        // Roles
        {"roles:ver", "Consultar roles y permisos"},

        // Funcionarios
        {"funcionarios:ver", "Consultar funcionarios"},
        {"funcionarios:crear", "Registrar funcionarios"},
        {"funcionarios:editar", "Editar funcionarios"},
        {"funcionarios:asignar_cargo", "Gestionar cargos de funcionarios"},

        // Estudiantes
        {"estudiantes:ver", "Consultar estudiantes"},
        {"estudiantes:crear", "Registrar estudiantes"},
        {"estudiantes:editar", "Editar estudiantes"},

        // Facultades
        {"facultades:ver", "Consultar facultades"},
        {"facultades:gestionar", "Gestionar facultades"},

        // Carreras
        {"carreras:ver", "Consultar carreras"},
        {"carreras:gestionar", "Gestionar carreras"},

        // Mallas curriculares
        {"mallas:ver", "Consultar mallas curriculares"},
        {"mallas:gestionar", "Gestionar mallas curriculares"},

        // Ramos y asignaturas
        {"ramos:ver", "Consultar ramos y asignaturas"},
        {"ramos:gestionar", "Gestionar ramos y asignaturas"},

        // Periodos academicos
        {"periodos:ver", "Consultar periodos academicos"},
        {"periodos:gestionar", "Gestionar periodos academicos"},

        // Cursos
        {"cursos:ver", "Consultar cursos"},
        {"cursos:crear", "Crear cursos"},
        {"cursos:editar", "Editar cursos"},
        {"cursos:cerrar", "Cerrar cursos"},

        // Trayectoria academica
        {"trayectoria:ver", "Consultar trayectoria academica"},
        {"trayectoria:gestionar", "Gestionar trayectoria academica"},

        // Inscripciones
        {"inscripciones:ver", "Consultar inscripciones academicas"},
        {"inscripciones:gestionar", "Gestionar inscripciones academicas"},

        // Evaluaciones
        {"evaluaciones:ver", "Consultar evaluaciones"},
        {"evaluaciones:crear", "Crear evaluaciones"},
        {"evaluaciones:editar", "Editar evaluaciones"},
        {"evaluaciones:eliminar", "Eliminar evaluaciones"},

        // Calificaciones
        {"calificaciones:ver", "Consultar calificaciones"},
        {"calificaciones:registrar", "Registrar calificaciones"},
        {"calificaciones:editar", "Editar calificaciones"},
        {"calificaciones:eliminar", "Eliminar calificaciones"},

        // Inteligencia artificial predictiva
        {"predicciones:ver", "Consultar predicciones"},
        {"predicciones:generar", "Generar predicciones"},

        // Inteligencia artificial generativa
        {"recomendaciones:ver", "Consultar recomendaciones"},
        {"recomendaciones:generar", "Generar recomendaciones"},

        // Reportes
        {"reportes:ver", "Consultar reportes"},
        {"reportes:exportar", "Exportar reportes"}
    };

    return catalogo;
}

// Matriz de permisos por rol.
const std::map<std::string, std::set<std::string>>&
CatalogoPermisos::rolPermisos() {

    static const std::map<std::string, std::set<std::string>>
    matriz = [] {

        std::set<std::string> todos;

        for (const auto& [codigo, nombre] : permisos()) {
            todos.insert(codigo);
        }

        return std::map<std::string, std::set<std::string>>{

            // ADMINISTRADOR: 50 permisos.
            {
                ADMINISTRADOR,
                todos
            },

            // ESTUDIANTE: 16 permisos.
            {
                ESTUDIANTE,
                {
                    "dashboard:estudiante",
                    "perfil:ver",
                    "carreras:ver",
                    "mallas:ver",
                    "ramos:ver",
                    "periodos:ver",
                    "cursos:ver",
                    "trayectoria:ver",
                    "inscripciones:ver",
                    "evaluaciones:ver",
                    "calificaciones:ver",
                    "predicciones:ver",
                    "recomendaciones:ver",
                    "recomendaciones:generar",
                    "reportes:ver",
                    "reportes:exportar"
                }
            },

            // DOCENTE: 24 permisos.
            {
                DOCENTE,
                {
                    "dashboard:academico",
                    "perfil:ver",
                    "estudiantes:ver",
                    "facultades:ver",
                    "carreras:ver",
                    "mallas:ver",
                    "ramos:ver",
                    "periodos:ver",
                    "cursos:ver",
                    "cursos:cerrar",
                    "inscripciones:ver",
                    "evaluaciones:ver",
                    "evaluaciones:crear",
                    "evaluaciones:editar",
                    "evaluaciones:eliminar",
                    "calificaciones:ver",
                    "calificaciones:registrar",
                    "calificaciones:editar",
                    "calificaciones:eliminar",
                    "predicciones:ver",
                    "predicciones:generar",
                    "recomendaciones:ver",
                    "reportes:ver",
                    "reportes:exportar"
                }
            },

            // JEFE DE CARRERA: 28 permisos.
            {
                JEFE_CARRERA,
                {
                    "dashboard:academico",
                    "perfil:ver",
                    "funcionarios:ver",
                    "estudiantes:ver",
                    "estudiantes:crear",
                    "estudiantes:editar",
                    "facultades:ver",
                    "carreras:ver",
                    "mallas:ver",
                    "mallas:gestionar",
                    "ramos:ver",
                    "ramos:gestionar",
                    "periodos:ver",
                    "cursos:ver",
                    "cursos:crear",
                    "cursos:editar",
                    "cursos:cerrar",
                    "trayectoria:ver",
                    "trayectoria:gestionar",
                    "inscripciones:ver",
                    "inscripciones:gestionar",
                    "evaluaciones:ver",
                    "calificaciones:ver",
                    "predicciones:ver",
                    "predicciones:generar",
                    "recomendaciones:ver",
                    "reportes:ver",
                    "reportes:exportar"
                }
            }
        };

    }();

    return matriz;
}

// Verificar si existe un permiso.
bool CatalogoPermisos::existePermiso(
    const std::string& codigo
) {

    for (const auto& [clave, nombre] : permisos()) {

        if (clave == codigo) {
            return true;
        }
    }

    return false;
}

// Obtener nombre de un rol mediante su ID.
std::optional<std::string> CatalogoPermisos::nombreRol(
    int idRol
) {

    auto it = idRoles().find(idRol);

    if (it == idRoles().end()) {
        return std::nullopt;
    }

    return it->second;
}

// Obtener ID mediante el nombre de un rol.
std::optional<int> CatalogoPermisos::idRol(
    const std::string& nombre
) {

    for (const auto& [id, rol] : idRoles()) {

        if (rol == nombre) {
            return id;
        }
    }

    return std::nullopt;
}

// Normalizar nombres de roles.
std::optional<std::string> CatalogoPermisos::rolCanonico(
    const std::string& nombreRol
) {

    static const std::map<std::string, std::string>
    canonicos = [] {

        std::map<std::string, std::string> mapa;

        for (const auto& [rol, codigos] : rolPermisos()) {

            mapa[Texto::normalizarSinTildes(rol)] = rol;
        }

        // Compatibilidad temporal con el frontend anterior.
        mapa[Texto::normalizarSinTildes("Académico")] =
            JEFE_CARRERA;

        return mapa;

    }();

    auto it = canonicos.find(
        Texto::normalizarSinTildes(nombreRol)
    );

    if (it == canonicos.end()) {
        return std::nullopt;
    }

    return it->second;
}

// Normalizar una lista de roles y eliminar duplicados.
std::vector<std::string> CatalogoPermisos::rolesCanonicos(
    const std::vector<std::string>& roles
) {

    std::vector<std::string> resultado;

    for (const auto& rol : roles) {

        auto canonico = rolCanonico(rol);

        if (
            canonico &&
            std::find(
                resultado.begin(),
                resultado.end(),
                *canonico
            ) == resultado.end()
        ) {
            resultado.push_back(*canonico);
        }
    }

    return resultado;
}

// Obtener el modulo al que pertenece un permiso.
std::string CatalogoPermisos::moduloDe(
    const std::string& codigo
) {

    return codigo.substr(0, codigo.find(':'));
}

// Verificar la consistencia interna del catalogo.
void CatalogoPermisos::verificarConsistencia() {

    if (idRoles().size() != 4) {
        throw std::logic_error(
            "El catalogo debe contener 4 roles."
        );
    }

    if (permisos().size() != 50) {
        throw std::logic_error(
            "El catalogo debe contener 50 permisos."
        );
    }

    std::set<std::string> codigosUnicos;

    for (const auto& [codigo, nombre] : permisos()) {

        if (!codigosUnicos.insert(codigo).second) {

            throw std::logic_error(
                "Permiso duplicado: " + codigo
            );
        }
    }

    const std::map<std::string, std::size_t> esperados = {
        {ESTUDIANTE, 16},
        {DOCENTE, 24},
        {JEFE_CARRERA, 28},
        {ADMINISTRADOR, 50}
    };

    if (rolPermisos().size() != esperados.size()) {
        throw std::logic_error(
            "Cantidad incorrecta de roles en la matriz."
        );
    }

    std::size_t totalAsignaciones = 0;

    for (const auto& [rol, codigos] : rolPermisos()) {

        auto esperado = esperados.find(rol);

        if (
            esperado == esperados.end() ||
            codigos.size() != esperado->second
        ) {
            throw std::logic_error(
                "Cantidad incorrecta de permisos para: " + rol
            );
        }

        for (const auto& codigo : codigos) {

            if (!existePermiso(codigo)) {

                throw std::logic_error(
                    "Permiso no definido para el rol " +
                    rol + ": " + codigo
                );
            }
        }

        totalAsignaciones += codigos.size();
    }

    if (totalAsignaciones != 118) {

        throw std::logic_error(
            "Deben existir 118 asignaciones de permisos."
        );
    }
}
