#pragma once

#include <boost/beast/http.hpp>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

#include "http/CuerpoJson.h"
#include "modelos/Usuario.h"

namespace http = boost::beast::http;

// Adaptador POO que traduce una petición Boost.Beast al contrato de dominio del módulo de funcionarios.
class PeticionBeast {
public:
    PeticionBeast(const http::request<http::string_body>& solicitud,
                  std::map<std::string, std::string> parametrosRuta = {});

    std::string parametro(const std::string& nombre) const;
    CuerpoJson cuerpo() const;
    Usuario usuarioActual() const;

private:
    std::string encabezado(http::field campo) const;

    const http::request<http::string_body>& solicitud_;
    std::map<std::string, std::string> parametrosRuta_;
};

// Guardia de autorización POO basada en roles y permisos del catálogo.
class RequierePermiso {
public:
    RequierePermiso(std::initializer_list<std::string> permisos);
    Usuario operator()(const PeticionBeast& peticion) const;

private:
    std::vector<std::string> permisos_;
};
