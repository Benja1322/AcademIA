#include "servicios/FuncionarioService.h"

#include <memory>

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"
#include "modelos/Funcionario.h"

using nlohmann::json;

json FuncionarioService::listar(
    const std::optional<std::string>& carreras
) const {
    return ErrorDeNegocio::traducir(ErrorInterno("Error interno al cargar la base de datos de funcionarios"),
                                    "Error al obtener funcionarios desde la base de datos:",
                                    [&] { return funcionarios_.listar(carreras); });
}

void FuncionarioService::registrar(const DatosFuncionarioNuevo& datos, const Usuario& actor) const {
    auto nombreRol = CatalogoPermisos::nombreRol(datos.idRol);
    if (!nombreRol || *nombreRol == CatalogoPermisos::ESTUDIANTE)
        throw DatosInvalidos("Rol inválido para un funcionario.");
    if (*nombreRol == CatalogoPermisos::ADMINISTRADOR && !actor.tienePermiso("usuarios:asignar_admin"))
        throw AccesoDenegado("Acceso denegado: no puedes registrar funcionarios como Administrador.");

    auto funcionario = std::make_shared<Funcionario>(
        Persona::Datos{
            .rut = datos.rut,
            .idUsuario = datos.rut,
            .nombres = datos.nombres,
            .apellidoPaterno = datos.apellidoPaterno,
            .apellidoMaterno = datos.apellidoMaterno.empty() ? std::nullopt : std::optional(datos.apellidoMaterno),
            .fechaNacimiento = datos.fechaNacimiento,
            .correoInstitucional = datos.correoInstitucional,
            .correoPersonal = datos.correoPersonal,
            .telefono = datos.telefono,
        },
        datos.fechaIngreso);
    Usuario cuenta = Usuario::nuevo(datos.rut, datos.correoInstitucional, datos.contrasena,
                                    Rol(datos.idRol, *nombreRol), funcionario);

    ErrorDeNegocio::traducir(ErrorInterno("Error interno al registrar el funcionario."),
                             "Error inesperado en base de datos al crear funcionario:",
                             [&] { usuarios_.crear(cuenta); });
}
