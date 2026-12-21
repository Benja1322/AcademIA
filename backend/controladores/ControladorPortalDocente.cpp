#include "ControladorPortalDocente.hpp"

#include "academico/GestorDashboardDocente.hpp"
#include "dominio/Excepciones.h"
#include "http/PeticionBeast.hpp"
#include "util/ValidadorRut.hpp"

#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include <charconv>
#include <cstdlib>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>

namespace http = boost::beast::http;
using Json = nlohmann::json;

namespace {

using Respuesta = http::response<http::string_body>;
using Solicitud = http::request<http::string_body>;

const std::string RUTA_DASHBOARD = "/api/portal-docente/dashboard";
const std::string RUTA_INDICADORES = "/api/portal-docente/indicadores";

Respuesta responder(http::status estado, const Json& contenido) {
    Respuesta res{estado, 11};
    res.set(http::field::content_type, "application/json; charset=utf-8");
    res.set(http::field::cache_control, "no-store");
    res.body() = contenido.dump();
    res.prepare_payload();
    return res;
}

Respuesta responderError(http::status estado, const std::string& mensaje) {
    return responder(estado, {
        {"error", mensaje},
        {"detail", mensaje}
    });
}

http::status codigoAStatus(int codigo) {
    switch (codigo) {
        case 400: return http::status::bad_request;
        case 401: return http::status::unauthorized;
        case 403: return http::status::forbidden;
        case 404: return http::status::not_found;
        case 409: return http::status::conflict;
        case 422: return http::status::unprocessable_entity;
        case 503: return http::status::service_unavailable;
        default:  return http::status::internal_server_error;
    }
}

std::string decodificarUrl(const std::string& texto) {
    std::string salida;
    salida.reserve(texto.size());
    for (std::size_t i = 0; i < texto.size(); ++i) {
        if (texto[i] == '%' && i + 2 < texto.size()) {
            const std::string hex = texto.substr(i + 1, 2);
            if (hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
                throw std::invalid_argument("Parametro de URL invalido.");
            }
            salida.push_back(static_cast<char>(std::strtol(hex.c_str(), nullptr, 16)));
            i += 2;
        } else if (texto[i] == '+') {
            salida.push_back(' ');
        } else {
            salida.push_back(texto[i]);
        }
    }
    return salida;
}

std::map<std::string, std::string> parsearConsulta(const std::string& destino) {
    std::map<std::string, std::string> mapa;
    const auto pos = destino.find('?');
    if (pos == std::string::npos) {
        return mapa;
    }
    const std::string qs = destino.substr(pos + 1);
    std::istringstream ss(qs);
    std::string par;
    while (std::getline(ss, par, '&')) {
        if (par.empty()) continue;
        const auto eq = par.find('=');
        if (eq == std::string::npos) {
            mapa[decodificarUrl(par)] = "";
        } else {
            mapa[decodificarUrl(par.substr(0, eq))] = decodificarUrl(par.substr(eq + 1));
        }
    }
    return mapa;
}

std::optional<int> parsearIdOpcional(
    const std::map<std::string, std::string>& q,
    const std::string& clave
) {
    auto it = q.find(clave);
    if (it == q.end() || it->second.empty()) {
        return std::nullopt;
    }
    int valor = 0;
    const auto& s = it->second;
    const auto res = std::from_chars(s.data(), s.data() + s.size(), valor);
    if (res.ec != std::errc{} || res.ptr != s.data() + s.size() || valor <= 0) {
        throw std::invalid_argument("El parametro " + clave + " debe ser un entero positivo.");
    }
    return valor;
}

std::string rutTitularAutenticado(const Usuario& usuario) {
    if (!usuario.titular()) {
        throw AccesoDenegado("La cuenta no tiene un titular asociado.");
    }
    const std::string rut = ValidadorRut::normalizar(usuario.titular()->rut());
    if (!ValidadorRut::validar(rut)) {
        throw AccesoDenegado("El RUT del titular autenticado no es valido.");
    }
    return rut;
}

bool esPersonalAcademico(const Usuario& usuario) {
    return usuario.esAdministrador() ||
           usuario.tieneRol("Jefe de Carrera") ||
           usuario.tieneRol("Docente");
}

Respuesta despacharSolicitud(const Solicitud& req) {
    PeticionBeast peticion(req);
    Usuario usuario = peticion.usuarioActual();
    usuario.asegurarActivo();

    if (usuario.debeCambiarContrasena()) {
        throw AccesoDenegado("Debes cambiar tu contrasena provisional antes de continuar.");
    }

    const std::string destino(req.target().data(), req.target().size());
    const std::string ruta = destino.substr(0, destino.find('?'));

    if (req.method() != http::verb::get) {
        auto res = responderError(http::status::method_not_allowed, "Metodo no permitido.");
        res.set(http::field::allow, "GET");
        return res;
    }

    GestorDashboardDocente gestor;

    // ==================================================
    // GET /api/portal-docente/dashboard
    // ==================================================
    if (ruta == RUTA_DASHBOARD) {
        if (!usuario.tieneRol("Docente")) {
            throw AccesoDenegado("El dashboard docente esta restringido al rol Docente.");
        }
        if (!usuario.tienePermiso("dashboard:academico")) {
            throw AccesoDenegado("No tienes permiso para consultar el dashboard academico.");
        }
        const std::string rut = rutTitularAutenticado(usuario);
        return responder(http::status::ok, gestor.dashboardDocente(rut));
    }

    // ==================================================
    // GET /api/portal-docente/indicadores
    // ==================================================
    if (ruta == RUTA_INDICADORES) {
        if (!esPersonalAcademico(usuario)) {
            throw AccesoDenegado("Los indicadores de rendimiento y riesgo por curso son exclusivos del personal academico.");
        }
        if (!usuario.tienePermiso("reportes:ver") && !usuario.tienePermiso("dashboard:academico")) {
            throw AccesoDenegado("No tienes permiso para consultar indicadores academicos.");
        }

        const auto q = parsearConsulta(destino);
        const auto idPeriodo = parsearIdOpcional(q, "id_periodo");
        const auto idCurso = parsearIdOpcional(q, "id_curso");

        // Administrador y Jefe de Carrera ven todos los cursos; Docente solo los suyos.
        const bool veTodos = usuario.esAdministrador() || usuario.tieneRol("Jefe de Carrera");
        const std::optional<std::string> rutDocente =
            veTodos ? std::nullopt : std::optional<std::string>(rutTitularAutenticado(usuario));

        return responder(
            http::status::ok,
            gestor.indicadoresRendimiento(rutDocente, idPeriodo, idCurso)
        );
    }

    return responderError(http::status::not_found, "Ruta no encontrada.");
}

} // namespace

bool ControladorPortalDocente::puedeManejar(const std::string& ruta) const {
    return ruta == RUTA_DASHBOARD || ruta == RUTA_INDICADORES;
}

http::response<http::string_body> ControladorPortalDocente::manejar(
    const http::request<http::string_body>& req
) {
    try {
        return despacharSolicitud(req);
    } catch (const ErrorDeNegocio& e) {
        return responderError(codigoAStatus(e.codigoHttp()), e.mensaje());
    } catch (const std::invalid_argument& e) {
        return responderError(http::status::bad_request, e.what());
    } catch (const pqxx::broken_connection& e) {
        std::cerr << "[PortalDocente] Error de conexion BD: " << e.what() << "\n";
        return responderError(
            http::status::service_unavailable,
            "No fue posible conectar con PostgreSQL."
        );
    } catch (const std::exception& e) {
        std::cerr << "[PortalDocente] Error interno: " << e.what() << "\n";
        return responderError(
            http::status::internal_server_error,
            "Ocurrio un error interno al consultar los indicadores docentes."
        );
    }
}
