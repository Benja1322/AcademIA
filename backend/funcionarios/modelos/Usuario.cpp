
#include "modelos/Usuario.h"

#include <algorithm>

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"
#include "dominio/Validaciones.h"
#include "seguridad/Hasher.h"
#include "util/Texto.h"

using nlohmann::json;

namespace {

    json opcional(
        const std::optional<std::string>& valor) {

        return valor ? json(*valor) : json(nullptr);
    }

}

std::optional<std::string> Rol::nombreCanonico() const {
    return CatalogoPermisos::rolCanonico(nombre_);
}

bool Rol::otorga(const std::string& codigo) const {

    if (!estaActivo()) {
        return false;
    }

    return std::any_of(
        permisos_.begin(),
        permisos_.end(),
        [&](const Permiso& p) {
            return p.codigo() == codigo &&
                   p.estaActivo();
        }
    );
}

std::set<std::string> Rol::codigosPermisos() const {

    std::set<std::string> codigos;

    if (!estaActivo()) {
        return codigos;
    }

    for (const auto& permiso : permisos_) {
        if (permiso.estaActivo()) {
            codigos.insert(permiso.codigo());
        }
    }

    return codigos;
}

Usuario::Usuario(Cuenta cuenta)
    : ConEstado(std::move(cuenta.estado)),
      idUsuario_(std::move(cuenta.idUsuario)),
      nombreUsuario_(std::move(cuenta.nombreUsuario)),
      contrasena_(std::move(cuenta.contrasena)),
      correoInstitucional_(
          std::move(cuenta.correoInstitucional)
      ),
      debeCambiarContrasena_(
          cuenta.debeCambiarContrasena
      ),
      motivoInhabilitacion_(
          std::move(cuenta.motivoInhabilitacion)
      ) {}

Usuario Usuario::nuevo(
    const std::string& rut,
    const std::string& correo,
    const std::string& contrasenaProvisional,
    const Rol& rol,
    std::shared_ptr<Persona> titular) {

    // PostgreSQL asignara el identificador definitivo.
    Usuario usuario(Cuenta{});

    usuario.asignarTitular(std::move(titular));

    usuario.validarRolCompatible(rol.nombre());

    usuario.asignarRol(rol);

    usuario.cambiarCorreo(correo);

    usuario.asignarContrasenaProvisional(
        contrasenaProvisional
    );

    return usuario;
}

Usuario Usuario::deRelleno(
    const std::string& hashContrasena) {

    return Usuario(
        Cuenta{.contrasena = hashContrasena}
    );
}

std::string Usuario::nombreUsuarioDesdeCorreo(
    const std::string& correo) {

    return Texto::minusculas(
        Texto::recortar(
            correo.substr(0, correo.find('@'))
        )
    );
}

std::string Usuario::normalizarRut(
    const std::string& rut) {

    std::string limpio;

    for (char c : rut) {
        if (c != '.') {
            limpio += c;
        }
    }

    return Texto::mayusculas(
        Texto::recortar(limpio)
    );
}

bool Usuario::es(
    const std::string& idUsuario) const {

    return !idUsuario_.empty() &&
           idUsuario_ == Texto::recortar(idUsuario);
}

bool Usuario::verificarContrasena(
    const std::string& contrasena) const {

    return !contrasena_.empty() &&
           Hasher::verificar(
               contrasena,
               contrasena_
           );
}

void Usuario::asignarContrasenaProvisional(
    const std::string& contrasena) {

    contrasena_ = Hasher::hash(contrasena);

    debeCambiarContrasena_ = true;
}

void Usuario::cambiarContrasena(
    const std::string& actual,
    const std::string& nueva) {

    std::string validada;

    try {

        validada = Validaciones::contrasena(nueva);

    } catch (const ValorInvalido& error) {

        throw DatosInvalidos(error.what());
    }

    if (actual == validada) {
        throw DatosInvalidos(
            "La nueva contraseña debe ser distinta "
            "de la actual."
        );
    }

    if (!verificarContrasena(actual)) {
        throw ContrasenaIncorrecta();
    }

    contrasena_ = Hasher::hash(validada);

    debeCambiarContrasena_ = false;
}

std::vector<Rol> Usuario::rolesActivos() const {

    std::vector<Rol> activos;

    std::copy_if(
        roles_.begin(),
        roles_.end(),
        std::back_inserter(activos),
        [](const Rol& r) {
            return r.estaActivo();
        }
    );

    return activos;
}

std::vector<std::string> Usuario::nombresRoles() const {

    std::vector<std::string> nombres;

    for (const auto& rol : rolesActivos()) {
        nombres.push_back(rol.nombre());
    }

    return CatalogoPermisos::rolesCanonicos(nombres);
}

std::optional<std::string> Usuario::rolPrincipal() const {

    auto nombres = nombresRoles();

    if (nombres.empty()) {
        return std::nullopt;
    }

    return nombres.front();
}

bool Usuario::tieneRol(
    const std::string& nombreRol) const {

    auto canonico =
        CatalogoPermisos::rolCanonico(nombreRol);

    if (!canonico) {
        return false;
    }

    auto nombres = nombresRoles();

    return std::find(
        nombres.begin(),
        nombres.end(),
        *canonico
    ) != nombres.end();
}

bool Usuario::esAdministrador() const {

    return tieneRol(
        CatalogoPermisos::ADMINISTRADOR
    );
}

std::vector<std::string> Usuario::permisos() const {

    std::set<std::string> codigos;

    for (const auto& rol : roles_) {
        codigos.merge(rol.codigosPermisos());
    }

    return {
        codigos.begin(),
        codigos.end()
    };
}

bool Usuario::tienePermiso(
    const std::string& codigo) const {

    return std::any_of(
        roles_.begin(),
        roles_.end(),
        [&](const Rol& r) {
            return r.otorga(codigo);
        }
    );
}

void Usuario::validarRolCompatible(
    const std::string& nombreRol) const {

    if (titular_ &&
        !titular_->admiteRol(nombreRol)) {

        throw Conflicto(
            "No se puede asignar el rol " +
            nombreRol +
            ": el usuario está registrado como " +
            titular_->tipo() +
            "."
        );
    }
}

void Usuario::asignarRol(const Rol& rol) {

    roles_ = {rol};
}

void Usuario::asegurarActivo() const {

    if (!estaActivo()) {
        throw CuentaInhabilitada();
    }
}

void Usuario::habilitar() {

    estado_ = ACTIVO;

    motivoInhabilitacion_.reset();
}

void Usuario::inhabilitar(
    const std::optional<std::string>& motivo) {

    estado_ = INACTIVO;

    motivoInhabilitacion_ = motivo;
}

void Usuario::cambiarEstado(
    const std::string& nuevoEstado,
    const std::optional<std::string>& motivo) {

    if (nuevoEstado == INACTIVO) {

        inhabilitar(motivo);

    } else if (nuevoEstado == ACTIVO) {

        habilitar();

    } else {

        throw DatosInvalidos(
            "Estado de usuario inválido."
        );
    }
}

void Usuario::cambiarCorreo(
    const std::string& correo) {

    // El nombre de usuario no depende del correo.
    correoInstitucional_ = correo;
}

void Usuario::actualizarDatos(
    const std::string& nombres,
    const std::string& apellidoPaterno,
    const std::string& apellidoMaterno,
    const std::string& correo) {

    cambiarCorreo(correo);

    if (titular_) {

        titular_->actualizarDatos(
            nombres,
            apellidoPaterno,
            apellidoMaterno,
            correo
        );
    }
}

json Usuario::datosSesion() const {

    return {
        {"id_usuario", idUsuario_},
        {"nombre_usuario", nombreUsuario_},
        {"roles", nombresRoles()},
        {"permisos", permisos()},
        {
            "debe_cambiar_contrasena",
            debeCambiarContrasena_
        }
    };
}

json Usuario::perfil() const {

    json datos = datosSesion();

    datos["rut"] =
        titular_
            ? json(titular_->rut())
            : json(nullptr);

    datos["nombres"] =
        titular_
            ? titular_->nombres()
            : "";

    datos["apellido_paterno"] =
        titular_
            ? titular_->apellidoPaterno()
            : "";

    datos["apellido_materno"] =
        titular_
            ? titular_->apellidoMaterno().value_or("")
            : "";

    datos["correo_institucional"] =
        correoInstitucional_;

    datos["tipo_titular"] =
        titular_
            ? json(titular_->tipo())
            : json(nullptr);

    datos["estado"] = estado_;

    return datos;
}

std::vector<json> Usuario::filasListado() const {

    json base = {

        {"id_usuario", idUsuario_},

        {
            "rut",
            titular_
                ? json(titular_->rut())
                : json(nullptr)
        },

        {"nombre_usuario", nombreUsuario_},

        {
            "nombres",
            titular_
                ? json(titular_->nombres())
                : json(nullptr)
        },

        {
            "apellido_paterno",
            titular_
                ? json(titular_->apellidoPaterno())
                : json(nullptr)
        },

        {
            "apellido_materno",
            titular_
                ? titular_->apellidoMaterno().value_or("")
                : ""
        },

        {"correo", correoInstitucional_},

        {"correo_institucional", correoInstitucional_},

        {
            "tipo_titular",
            titular_
                ? json(titular_->tipo())
                : json(nullptr)
        },

        {"estado", estado_},

        {
            "motivo_inhabilitacion",
            opcional(motivoInhabilitacion_)
        }
    };

    std::vector<json> filas;

    if (roles_.empty()) {

        base["rol"] = nullptr;

        filas.push_back(base);
    }

    for (const auto& rol : roles_) {

        json fila = base;

        fila["rol"] = rol.nombre();

        filas.push_back(fila);
    }

    return filas;
}
