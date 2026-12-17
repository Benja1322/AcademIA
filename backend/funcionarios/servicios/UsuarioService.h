#pragma once

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "dominio/Excepciones.h"
#include "modelos/Usuario.h"
#include "repositorios/UsuarioRepositorio.h"

struct DatosUsuario {
    int idRol = 0;
    std::string nombres;
    std::string apellidos;
    std::string correoInstitucional;
};

struct DatosUsuarioNuevo : DatosUsuario {
    std::string rut;
    std::string contrasenaProvisional;
};

// `actor` es el usuario autenticado que hace la acción.
class UsuarioService {
public:
    explicit UsuarioService(std::shared_ptr<const UsuarioRepositorio> repositorio = nullptr);

    nlohmann::json listarUsuarios() const;
    nlohmann::json resumen() const;

    UsuarioRepositorio::CuentaCreada crearUsuario(const DatosUsuarioNuevo& datos, const Usuario& actor) const;
    void actualizarUsuario(const std::string& idUsuario, const DatosUsuario& datos, const Usuario& actor) const;
    void cambiarEstado(const std::string& idUsuario, const std::string& nuevoEstado, const std::optional<std::string>& motivo,
                       const Usuario& actor) const;
    void restablecerContrasena(const std::string& idUsuario, const std::string& contrasenaProvisional,
                               const Usuario& actor) const;
    void eliminarUsuario(const std::string& idUsuario, const Usuario& actor) const;
    void cambiarMiContrasena(Usuario actor, const std::string& actual, const std::string& nueva) const;

private:
    static std::pair<std::string, std::string> separarApellidos(const std::string& apellidos);
    static Rol rol(int idRol);
    static NoEncontrado noExiste(const std::string& idUsuario);
    Usuario objetivo(const std::string& idUsuario) const;
    static void exigirPermisoAdmin(const Usuario& actor, const std::string& accion);
    // El sistema no puede quedar sin ningún Administrador activo.
    void asegurarOtroAdminActivo(const Usuario& objetivo) const;

    std::shared_ptr<const UsuarioRepositorio> repositorio_;
};