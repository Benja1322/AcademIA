#pragma once

#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "modelos/Entidad.h"
#include "modelos/Persona.h"

class Permiso : public ConEstado {
public:
    Permiso(std::optional<int> idPermiso, std::string codigo, std::string nombre, std::string modulo,
            std::string estado = ACTIVO)
        : ConEstado(std::move(estado)),
          idPermiso_(idPermiso),
          codigo_(std::move(codigo)),
          nombre_(std::move(nombre)),
          modulo_(std::move(modulo)) {}

    std::optional<int> idPermiso() const { return idPermiso_; }
    const std::string& codigo() const { return codigo_; }
    const std::string& nombre() const { return nombre_; }
    const std::string& modulo() const { return modulo_; }

private:
    std::optional<int> idPermiso_;
    std::string codigo_;
    std::string nombre_;
    std::string modulo_;
};

class Rol : public ConEstado {
public:
    Rol(std::optional<int> idRol, std::string nombre, std::string estado = ACTIVO)
        : ConEstado(std::move(estado)), idRol_(idRol), nombre_(std::move(nombre)) {}

    std::optional<int> idRol() const { return idRol_; }
    const std::string& nombre() const { return nombre_; }
    const std::vector<Permiso>& permisos() const { return permisos_; }

    void agregarPermiso(Permiso permiso) { permisos_.push_back(std::move(permiso)); }

    std::optional<std::string> nombreCanonico() const;
    bool otorga(const std::string& codigo) const;
    // Un rol inactivo no otorga nada.
    std::set<std::string> codigosPermisos() const;

private:
    std::optional<int> idRol_;
    std::string nombre_;
    std::vector<Permiso> permisos_;
};

// Cuenta de acceso. El titular es la Persona (estudiante o funcionario) dueña de la cuenta.
class Usuario : public ConEstado {
public:
    struct Cuenta {
        std::string idUsuario;
        std::string nombreUsuario;
        std::string contrasena;  // hash Argon2
        std::string correoInstitucional;
        std::string estado = ACTIVO;
        bool debeCambiarContrasena = false;
        std::optional<std::string> motivoInhabilitacion;
    };

    Usuario() = default;
    explicit Usuario(Cuenta cuenta);

    static Usuario nuevo(const std::string& rut, const std::string& correo, const std::string& contrasenaProvisional,
                         const Rol& rol, std::shared_ptr<Persona> titular);

    static Usuario deRelleno(const std::string& hashContrasena);

    static std::string nombreUsuarioDesdeCorreo(const std::string& correo);
    static std::string normalizarRut(const std::string& rut);

    const std::string& idUsuario() const { return idUsuario_; }
    const std::string& nombreUsuario() const { return nombreUsuario_; }
    const std::string& contrasena() const { return contrasena_; }
    const std::string& correoInstitucional() const { return correoInstitucional_; }
    bool debeCambiarContrasena() const { return debeCambiarContrasena_; }
    const std::optional<std::string>& motivoInhabilitacion() const { return motivoInhabilitacion_; }
    const std::vector<Rol>& roles() const { return roles_; }
    const std::shared_ptr<Persona>& titular() const { return titular_; }

    void agregarRol(Rol rol) { roles_.push_back(std::move(rol)); }
    void asignarTitular(std::shared_ptr<Persona> titular) { titular_ = std::move(titular); }

    bool es(const std::string& rut) const;

    bool verificarContrasena(const std::string& contrasena) const;
    void asignarContrasenaProvisional(const std::string& contrasena);
    void cambiarContrasena(const std::string& actual, const std::string& nueva);

    std::vector<Rol> rolesActivos() const;
    std::vector<std::string> nombresRoles() const;
    std::optional<std::string> rolPrincipal() const;
    bool tieneRol(const std::string& nombreRol) const;
    bool esAdministrador() const;
    std::vector<std::string> permisos() const;
    bool tienePermiso(const std::string& codigo) const;
    void validarRolCompatible(const std::string& nombreRol) const;
    // La interfaz maneja un solo rol por usuario, así que reemplaza los anteriores.
    void asignarRol(const Rol& rol);

    void asegurarActivo() const;
    void habilitar();
    void inhabilitar(const std::optional<std::string>& motivo);
    void cambiarEstado(const std::string& nuevoEstado, const std::optional<std::string>& motivo);

    // El nombre de usuario es la parte del correo antes de la @.
    void cambiarCorreo(const std::string& correo);
    void actualizarDatos(const std::string& nombres, const std::string& apellidoPaterno,
                         const std::string& apellidoMaterno, const std::string& correo);

    nlohmann::json datosSesion() const;
    nlohmann::json perfil() const;
    // Una fila por rol asignado (o una sola si no tiene rol).
    std::vector<nlohmann::json> filasListado() const;

private:
    std::string idUsuario_;
    std::string nombreUsuario_;
    std::string contrasena_;
    std::string correoInstitucional_;
    bool debeCambiarContrasena_ = false;
    std::optional<std::string> motivoInhabilitacion_;
    std::vector<Rol> roles_;
    std::shared_ptr<Persona> titular_;
};
