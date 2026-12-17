#include "servicios/RolService.h"

#include "dominio/Excepciones.h"

nlohmann::json RolService::matrizPermisos() const {
    return ErrorDeNegocio::traducir(ErrorInterno("No se pudo cargar la matriz de roles y permisos."),
                                    "ERROR AL LEER LA MATRIZ DE PERMISOS:",
                                    [&] { return repositorio_.matrizRolesPermisos(); });
}
