#include "http/PeticionBeast.hpp"

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"
#include "servicios/Autenticacion.h"
#include "util/Texto.h"

PeticionBeast::PeticionBeast(const http::request<http::string_body>& solicitud,
                             std::map<std::string, std::string> parametrosRuta)
    : solicitud_(solicitud), parametrosRuta_(std::move(parametrosRuta)) {}

std::string PeticionBeast::parametro(const std::string& nombre) const {
    auto it = parametrosRuta_.find(nombre);
    return it == parametrosRuta_.end() ? "" : it->second;
}

std::string PeticionBeast::encabezado(http::field campo) const {
    auto it = solicitud_.find(campo);
    return it == solicitud_.end() ? std::string() : std::string(it->value());
}

CuerpoJson PeticionBeast::cuerpo() const {
    return CuerpoJson(solicitud_.body(), encabezado(http::field::content_type));
}

Usuario PeticionBeast::usuarioActual() const {
    std::string autorizacion = encabezado(http::field::authorization);
    auto espacio = autorizacion.find(' ');
    std::string esquema = autorizacion.substr(0, espacio);
    std::string credencial = espacio == std::string::npos ? "" : autorizacion.substr(espacio + 1);
    if (esquema.empty() || credencial.empty() || Texto::minusculas(esquema) != "bearer") {
        throw NoAutenticado();
    }
    return Autenticacion().usuarioDelToken(credencial);
}

RequierePermiso::RequierePermiso(std::initializer_list<std::string> permisos) : permisos_(permisos) {
    for (const auto& permiso : permisos_) {
        if (!CatalogoPermisos::existePermiso(permiso)) {
            throw std::logic_error("Permiso no definido en el catálogo: " + permiso);
        }
    }
}

Usuario RequierePermiso::operator()(const PeticionBeast& peticion) const {
    Usuario usuario = peticion.usuarioActual();
    if (usuario.debeCambiarContrasena()) {
        throw AccesoDenegado("Debes cambiar tu contraseña provisional antes de continuar.");
    }
    std::vector<std::string> faltantes;
    for (const auto& permiso : permisos_) {
        if (!usuario.tienePermiso(permiso)) {
            faltantes.push_back(permiso);
        }
    }
    if (!faltantes.empty()) {
        throw AccesoDenegado("Acceso denegado: no tienes permiso para esta acción (" +
                             Texto::unir(faltantes, ", ") + ").");
    }
    return usuario;
}
