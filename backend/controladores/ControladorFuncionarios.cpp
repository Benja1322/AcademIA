
#include "ControladorFuncionarios.hpp"

#include <cstdlib>

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"
#include "dominio/Validaciones.h"
#include "http/PeticionBeast.hpp"
#include "servicios/Autenticacion.h"
#include "servicios/FuncionarioService.h"
#include "servicios/RolService.h"
#include "servicios/UsuarioService.h"
#include "util/Registro.h"
#include "util/Texto.h"
#include "seguridad_academica/AlcanceCarrera.hpp"

using nlohmann::json;

namespace {

    void leerDatosPersonalesUsuario(
        CuerpoJson& cuerpo,
        DatosUsuario& datos) {

        datos.idRol = cuerpo.entero("id_rol");

        datos.nombres = cuerpo.texto(
            "nombres",
            [](const std::string& v) {
                return Validaciones::nombre(
                    v, "El nombre"
                );
            }
        );

        datos.apellidos = cuerpo.texto(
            "apellidos",
            [](const std::string& v) {
                return Validaciones::nombre(
                    v, "El apellido"
                );
            }
        );

        datos.correoInstitucional = cuerpo.texto(
            "correo_institucional",
            Validaciones::correoInstitucional
        );
    }

    bool identificadorValido(
        const std::string& idUsuario) {

        return !idUsuario.empty() &&
               idUsuario.front() != '0' &&
               idUsuario.find_first_not_of(
                   "0123456789"
               ) == std::string::npos;
    }

    http::status enteroAStatus(int codigo) {

        switch (codigo) {

            case 200:
                return http::status::ok;

            case 201:
                return http::status::created;

            case 400:
                return http::status::bad_request;

            case 401:
                return http::status::unauthorized;

            case 403:
                return http::status::forbidden;

            case 404:
                return http::status::not_found;

            case 409:
                return http::status::conflict;

            case 422:
                return http::status::unprocessable_entity;

            case 503:
                return http::status::service_unavailable;

            default:
                return http::status::internal_server_error;
        }
    }

} // namespace

std::string ControladorFuncionarios::decodificarUrl(
    const std::string& texto) {

    std::string salida;

    salida.reserve(texto.size());

    for (std::size_t i = 0; i < texto.size(); ++i) {

        if (texto[i] == '%' && i + 2 < texto.size()) {

            auto hex = texto.substr(i + 1, 2);

            if (hex.find_first_not_of(
                    "0123456789abcdefABCDEF"
                ) != std::string::npos) {

                throw DatosInvalidos(
                    "Identificador de URL invalido."
                );
            }

            salida.push_back(
                static_cast<char>(
                    std::strtol(
                        hex.c_str(), nullptr, 16
                    )
                )
            );

            i += 2;

        } else if (texto[i] == '+') {

            salida.push_back(' ');

        } else {

            salida.push_back(texto[i]);
        }
    }

    return salida;
}

http::response<http::string_body>
ControladorFuncionarios::responderJson(
    http::status estado,
    const json& cuerpo,
    unsigned version) {

    http::response<http::string_body> res{
        estado,
        version
    };

    res.set(
        http::field::content_type,
        "application/json; charset=utf-8"
    );

    res.set(
        http::field::cache_control,
        "no-store"
    );

    aplicarCors(res);

    res.body() = cuerpo.dump(
        -1,
        ' ',
        false,
        json::error_handler_t::replace
    );

    res.prepare_payload();

    return res;
}

bool ControladorFuncionarios::puedeManejar(
    const std::string& ruta) const {

    return ruta == "/api/login" ||
           ruta == "/api/mi-perfil" ||
           ruta == "/api/mi-perfil/contrasena" ||
           ruta == "/api/admin/resumen" ||
           ruta == "/api/roles/permisos" ||
           ruta == "/api/estudiante/panel" ||
           ruta == "/api/admin/panel" ||
           ruta == "/api/academico/panel" ||
           ruta == "/api/funcionarios" ||
           ruta == "/api/usuarios" ||
           empiezaCon(ruta, "/api/usuarios/") ||
           ruta == "/api/recuperar-contrasena" ||
           ruta == "/api/restablecer-contrasena" ||
           ruta == "/api/restablecer-contrasena/validar";
}

http::response<http::string_body>
ControladorFuncionarios::manejar(
    const http::request<http::string_body>& req) {

    static const RequierePermiso permVerPerfil{
        "perfil:ver"
    };

    static const RequierePermiso permVerUsuarios{
        "usuarios:ver"
    };

    static const RequierePermiso permCrearUsuarios{
        "usuarios:crear"
    };

    static const RequierePermiso permEditarUsuarios{
        "usuarios:editar"
    };

    static const RequierePermiso permEstadoUsuarios{
        "usuarios:cambiar_estado"
    };

    static const RequierePermiso permRestablecer{
        "usuarios:restablecer_contrasena"
    };

    static const RequierePermiso permEliminarUsuarios{
        "usuarios:eliminar"
    };

    static const RequierePermiso permVerFuncionarios{
        "funcionarios:ver"
    };

    static const RequierePermiso permCrearFuncionarios{
        "funcionarios:crear"
    };

    static const RequierePermiso permVerRoles{
        "roles:ver"
    };

    static const RequierePermiso permPanelEstudiante{
        "dashboard:estudiante"
    };

    static const RequierePermiso permPanelAdmin{
        "usuarios:ver",
        "roles:ver"
    };

    static const RequierePermiso permPanelAcademico{
        "dashboard:academico"
    };

    const std::string ruta = rutaSinQuery(req);

    const auto metodo = req.method();

    const unsigned version = req.version();

    try {

        // ==========================================
        // INICIO DE SESION
        // ==========================================

        if (ruta == "/api/login" &&
            metodo == http::verb::post) {

            PeticionBeast peticion(req);

            CuerpoJson cuerpo = peticion.cuerpo();

            auto nombreUsuario =
                cuerpo.textoOpcional("nombre_usuario");

            auto identificador =
                cuerpo.textoOpcional("identificador");

            auto idAnterior =
                cuerpo.textoOpcional("id_usuario");

            std::string contrasena =
                cuerpo.texto("contrasena");

            cuerpo.verificar();

            std::string credencial;

            if (nombreUsuario &&
                !Texto::recortar(*nombreUsuario).empty()) {

                credencial = *nombreUsuario;

            } else if (identificador &&
                       !Texto::recortar(*identificador).empty()) {

                credencial = *identificador;

            } else {

                credencial = idAnterior.value_or("");
            }

            Autenticacion autenticacion;

            Usuario usuario =
                autenticacion.iniciarSesion(
                    credencial,
                    contrasena
                );

            return responderJson(
                http::status::ok,
                {
                    {
                        "mensaje",
                        "Inicio de sesion exitoso"
                    },
                    {
                        "access_token",
                        autenticacion.emitirToken(usuario)
                    },
                    {
                        "token_type",
                        "bearer"
                    },
                    {
                        "rol",
                        usuario.rolPrincipal()
                            ? json(*usuario.rolPrincipal())
                            : json(nullptr)
                    },
                    {
                        "usuario",
                        usuario.datosSesion()
                    }
                },
                version
            );
        }

        // ==========================================
        // PERFIL DEL USUARIO
        // ==========================================

        if (ruta == "/api/mi-perfil" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            Usuario usuario =
                permVerPerfil(peticion);

            return responderJson(
                http::status::ok,
                usuario.perfil(),
                version
            );
        }

        // ==========================================
        // CAMBIO DE CONTRASENA PERSONAL
        // ==========================================

        if (ruta == "/api/mi-perfil/contrasena" &&
            metodo == http::verb::post) {

            PeticionBeast peticion(req);

            Usuario usuario =
                permVerPerfil(peticion);

            CuerpoJson cuerpo = peticion.cuerpo();

            std::string actual =
                cuerpo.texto("contrasena_actual");

            std::string nueva =
                cuerpo.texto("contrasena_nueva");

            cuerpo.verificar();

            UsuarioService().cambiarMiContrasena(
                usuario,
                actual,
                nueva
            );

            return responderJson(
                http::status::ok,
                {
                    {
                        "mensaje",
                        "Contrasena actualizada exitosamente. "
                        "Debes iniciar sesion nuevamente."
                    },
                    {
                        "requiere_nueva_sesion",
                        true
                    }
                },
                version
            );
        }

        // ==========================================
        // RESUMEN ADMINISTRATIVO
        // ==========================================

        if (ruta == "/api/admin/resumen" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            permVerUsuarios(peticion);

            return responderJson(
                http::status::ok,
                UsuarioService().resumen(),
                version
            );
        }

        // ==========================================
        // ROLES Y PERMISOS
        // ==========================================

        if (ruta == "/api/roles/permisos" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            permVerRoles(peticion);

            return responderJson(
                http::status::ok,
                RolService().matrizPermisos(),
                version
            );
        }

        // ==========================================
        // PANEL ESTUDIANTE
        // ==========================================

        if (ruta == "/api/estudiante/panel" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            Usuario usuario =
                permPanelEstudiante(peticion);

            return responderJson(
                http::status::ok,
                {
                    {
                        "mensaje",
                        "Bienvenido al panel de estudiante"
                    },
                    {
                        "id_usuario",
                        usuario.idUsuario()
                    }
                },
                version
            );
        }

        // ==========================================
        // PANEL ADMINISTRADOR
        // ==========================================

        if (ruta == "/api/admin/panel" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            Usuario usuario =
                permPanelAdmin(peticion);

            return responderJson(
                http::status::ok,
                {
                    {
                        "mensaje",
                        "Bienvenido al panel de administracion"
                    },
                    {
                        "id_usuario",
                        usuario.idUsuario()
                    }
                },
                version
            );
        }

        // ==========================================
        // PANEL ACADEMICO
        // ==========================================

        if (ruta == "/api/academico/panel" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            Usuario usuario =
                permPanelAcademico(peticion);

            return responderJson(
                http::status::ok,
                {
                    {
                        "mensaje",
                        "Bienvenido al panel academico"
                    },
                    {
                        "id_usuario",
                        usuario.idUsuario()
                    }
                },
                version
            );
        }

        // ==========================================
        // FUNCIONARIOS
        // Temporalmente deshabilitado.
        // ==========================================

        if (ruta == "/api/funcionarios" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            Usuario usuario =
                permVerFuncionarios(peticion);

            return responderJson(
                http::status::ok,

                FuncionarioService().listar(
                    AlcanceCarrera(usuario)
                        .parametroCarreras()
                ),

                version
            );
        }

        if (ruta == "/api/funcionarios" &&
            metodo == http::verb::post) {

            PeticionBeast peticion(req);

            permCrearFuncionarios(peticion);

            return responderJson(
                http::status::service_unavailable,
                {
                    {
                        "detail",
                        "El registro de funcionarios "
                        "se encuentra temporalmente "
                        "deshabilitado."
                    }
                },
                version
            );
        }

        // ==========================================
        // LISTADO DE USUARIOS
        // ==========================================

        if (ruta == "/api/usuarios" &&
            metodo == http::verb::get) {

            PeticionBeast peticion(req);

            permVerUsuarios(peticion);

            return responderJson(
                http::status::ok,
                UsuarioService().listarUsuarios(),
                version
            );
        }

        // ==========================================
        // CREACION DE USUARIOS
        // ==========================================

        if (ruta == "/api/usuarios" &&
            metodo == http::verb::post) {

            PeticionBeast peticion(req);

            Usuario actor =
                permCrearUsuarios(peticion);

            CuerpoJson cuerpo = peticion.cuerpo();

            DatosUsuarioNuevo datos;

            leerDatosPersonalesUsuario(
                cuerpo,
                datos
            );

            datos.rut = cuerpo.texto(
                "rut",
                Validaciones::rut
            );

            datos.contrasenaProvisional =
                cuerpo.texto(
                    "contrasena_provisional",
                    Validaciones::contrasena
                );

            cuerpo.verificar();

            auto cuenta =
                UsuarioService().crearUsuario(
                    datos,
                    actor
                );

            return responderJson(
                http::status::created,
                {
                    {
                        "mensaje",
                        "Usuario creado exitosamente"
                    },
                    {
                        "id_usuario",
                        cuenta.idUsuario
                    },
                    {
                        "nombre_usuario",
                        cuenta.nombreUsuario
                    }
                },
                version
            );
        }

        // ==========================================
        // OPERACIONES SOBRE UNA CUENTA
        // ==========================================

        if (empiezaCon(ruta, "/api/usuarios/")) {

            std::string resto = ruta.substr(
                std::string("/api/usuarios/").size()
            );

            auto barra = resto.find('/');

            std::string idUsuario = decodificarUrl(
                barra == std::string::npos
                    ? resto
                    : resto.substr(0, barra)
            );

            std::string accion =
                barra == std::string::npos
                    ? ""
                    : resto.substr(barra);

            PeticionBeast peticion(
                req,
                {{"id_usuario", idUsuario}}
            );

            if (!identificadorValido(idUsuario)) {

                throw DatosInvalidos(
                    "El identificador de usuario "
                    "debe ser un entero positivo."
                );
            }

            // --------------------------------------
            // ACTUALIZAR USUARIO
            // --------------------------------------

            if (accion.empty() &&
                metodo == http::verb::put) {

                Usuario actor =
                    permEditarUsuarios(peticion);

                CuerpoJson cuerpo = peticion.cuerpo();

                DatosUsuario datos;

                leerDatosPersonalesUsuario(
                    cuerpo,
                    datos
                );

                cuerpo.verificar();

                UsuarioService().actualizarUsuario(
                    peticion.parametro("id_usuario"),
                    datos,
                    actor
                );

                return responderJson(
                    http::status::ok,
                    {
                        {
                            "mensaje",
                            "Cuenta de usuario actualizada "
                            "exitosamente"
                        }
                    },
                    version
                );
            }

            // --------------------------------------
            // CAMBIAR ESTADO
            // --------------------------------------

            if (accion == "/estado" &&
                metodo == http::verb::patch) {

                Usuario actor =
                    permEstadoUsuarios(peticion);

                CuerpoJson cuerpo = peticion.cuerpo();

                std::string estado = cuerpo.literal(
                    "estado",
                    {ACTIVO, INACTIVO}
                );

                auto motivo = cuerpo.textoOpcional(
                    "motivo",
                    Validaciones::motivo
                );

                cuerpo.verificar();

                UsuarioService().cambiarEstado(
                    peticion.parametro("id_usuario"),
                    estado,
                    motivo,
                    actor
                );

                return responderJson(
                    http::status::ok,
                    {
                        {
                            "mensaje",
                            "Estado cambiado a " +
                            estado +
                            " exitosamente"
                        },
                        {
                            "estado",
                            estado
                        }
                    },
                    version
                );
            }

            // --------------------------------------
            // RESTABLECER CONTRASENA
            // --------------------------------------

            if (accion == "/contrasena" &&
                metodo == http::verb::patch) {

                Usuario actor =
                    permRestablecer(peticion);

                CuerpoJson cuerpo = peticion.cuerpo();

                std::string contrasena = cuerpo.texto(
                    "contrasena_provisional",
                    Validaciones::contrasena
                );

                cuerpo.verificar();

                UsuarioService().restablecerContrasena(
                    peticion.parametro("id_usuario"),
                    contrasena,
                    actor
                );

                return responderJson(
                    http::status::ok,
                    {
                        {
                            "mensaje",
                            "Contrasena restablecida. "
                            "Las sesiones anteriores "
                            "ya no son validas."
                        }
                    },
                    version
                );
            }

            // --------------------------------------
            // ELIMINAR USUARIO
            // --------------------------------------

            if (accion.empty() &&
                metodo == http::verb::delete_) {

                Usuario actor =
                    permEliminarUsuarios(peticion);

                UsuarioService().eliminarUsuario(
                    peticion.parametro("id_usuario"),
                    actor
                );

                return responderJson(
                    http::status::ok,
                    {
                        {
                            "mensaje",
                            "Usuario eliminado exitosamente"
                        },
                        {
                            "id_usuario",
                            idUsuario
                        }
                    },
                    version
                );
            }
        }

        // ==========================================
        // RECUPERACION DE CONTRASENA POR CORREO
        // Temporalmente deshabilitada.
        // ==========================================

        if (
            (
                ruta == "/api/recuperar-contrasena" ||
                ruta == "/api/restablecer-contrasena" ||
                ruta == "/api/restablecer-contrasena/validar"
            ) &&
            metodo == http::verb::post
        ) {

            return responderJson(
                http::status::service_unavailable,
                {
                    {
                        "detail",
                        "La recuperacion de contrasena "
                        "por correo se encuentra "
                        "temporalmente deshabilitada. "
                        "Contacta a un administrador."
                    }
                },
                version
            );
        }

        return responderJson(
            http::status::method_not_allowed,
            {
                {
                    "detail",
                    "Metodo no permitido"
                }
            },
            version
        );

    } catch (const ErrorValidacion& error) {

        json errores = json::array();

        for (const auto& detalle : error.detalles()) {

            errores.push_back(
                {
                    {
                        "campo",
                        detalle.campo
                    },
                    {
                        "mensaje",
                        detalle.mensaje
                    }
                }
            );
        }

        return responderJson(
            http::status::unprocessable_entity,
            {
                {
                    "detail",
                    error.what()
                },
                {
                    "error",
                    error.what()
                },
                {
                    "errores",
                    errores
                }
            },
            version
        );

    } catch (const ErrorDeNegocio& error) {

        return responderJson(
            enteroAStatus(error.codigoHttp()),
            {
                {
                    "detail",
                    error.mensaje()
                },
                {
                    "error",
                    error.mensaje()
                }
            },
            version
        );

    } catch (const std::exception& error) {

        Registro::error(
            "ERROR NO CONTROLADO en "
            "ControladorFuncionarios (" +
            ruta +
            "):",
            error.what()
        );

        return responderJson(
            http::status::internal_server_error,
            {
                {
                    "detail",
                    "Error interno del servidor"
                },
                {
                    "error",
                    "Error interno del servidor"
                }
            },
            version
        );
    }
}
