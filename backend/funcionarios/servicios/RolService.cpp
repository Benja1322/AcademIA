#include "servicios/RolService.h"

#include "dominio/Excepciones.h"
#include "dominio/PoliticaPermisos.h"

nlohmann::json RolService::matrizPermisos() const {
    return ErrorDeNegocio::traducir(ErrorInterno("No se pudo cargar la matriz de roles y permisos."),
                                    "ERROR AL LEER LA MATRIZ DE PERMISOS:",
                                    [&] { return repositorio_.matrizRolesPermisos(); });
}

nlohmann::json RolService::matrizEditable() const {
    return ErrorDeNegocio::traducir(
        ErrorInterno("No se pudo cargar la matriz de roles y permisos."),
        "ERROR AL LEER LA MATRIZ EDITABLE:", [&] {
            // Se lee antes la version: si la matriz cambia entre ambas
            // consultas, al guardar se informa un conflicto.
            const nlohmann::json versiones = repositorio_.versionesPermisos();
            nlohmann::json matriz = repositorio_.matrizRolesPermisos();

            for (auto& fila : matriz["roles"]) {
                const std::string rol = fila["rol"].get<std::string>();
                nlohmann::json noPermitidos = nlohmann::json::object();

                for (const auto& permiso : matriz["permisos"]) {
                    const std::string codigo = permiso["clave"].get<std::string>();
                    if (auto motivo = PoliticaPermisos::motivoRechazo(rol, codigo)) noPermitidos[codigo] = *motivo;
                }

                fila["version"] = versiones.value(std::to_string(fila["id_rol"].get<int>()), "");
                fila["obligatorios"] = PoliticaPermisos::obligatorios(rol);
                fila["no_permitidos"] = noPermitidos;
            }
            return matriz;
        });
}

nlohmann::json RolService::actualizarPermisos(int idRol, const std::vector<std::string>& permisos,
                                              const std::string& version, const Usuario& actor) const {
    CambioPermisosRol cambio;
    cambio.idRol = idRol;
    cambio.permisos = {permisos.begin(), permisos.end()};
    cambio.version = version;
    cambio.idUsuario = actor.idUsuario();
    cambio.nombreUsuario = actor.nombreUsuario();

    return ErrorDeNegocio::traducir(
        ErrorInterno("No se pudieron actualizar los permisos del rol."), "ERROR AL ACTUALIZAR PERMISOS DEL ROL:",
        [&] { return repositorio_.reemplazarPermisos(cambio, PoliticaPermisos::validarCambio); });
}
