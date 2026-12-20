#include "ControladorSimulacionEstudiante.hpp"

#include "academico/SimuladorDuracion.hpp"
#include "dominio/Excepciones.h"
#include "http/PeticionBeast.hpp"
#include "util/ValidadorRut.hpp"

#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include <charconv>
#include <cstdlib>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace http = boost::beast::http;
using Json = nlohmann::json;

namespace {

using Respuesta = http::response<http::string_body>;
using Solicitud = http::request<http::string_body>;

const std::string RUTA_SIMULACION = "/api/simulacion/duracion";
const std::string RUTA_DASHBOARD = "/api/portal-estudiante/dashboard";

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

int parsearEnteroOpcional(
    const std::map<std::string, std::string>& q,
    const std::string& clave,
    int defecto,
    int minimo,
    int maximo
) {
    auto it = q.find(clave);
    if (it == q.end() || it->second.empty()) {
        return defecto;
    }
    int valor = 0;
    const auto& s = it->second;
    const auto res = std::from_chars(s.data(), s.data() + s.size(), valor);
    if (res.ec != std::errc{} || res.ptr != s.data() + s.size()) {
        throw std::invalid_argument("El parametro " + clave + " debe ser un numero entero.");
    }
    if (valor < minimo || valor > maximo) {
        throw std::invalid_argument(
            "El parametro " + clave + " debe estar entre " +
            std::to_string(minimo) + " y " + std::to_string(maximo) + "."
        );
    }
    return valor;
}

std::vector<std::string> dividirComas(const std::string& texto) {
    std::vector<std::string> lista;
    if (texto.empty()) {
        return lista;
    }
    std::istringstream ss(texto);
    std::string item;
    while (std::getline(ss, item, ',')) {
        const auto ini = item.find_first_not_of(" \t\r\n");
        if (ini == std::string::npos) continue;
        const auto fin = item.find_last_not_of(" \t\r\n");
        lista.push_back(item.substr(ini, fin - ini + 1));
    }
    return lista;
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

    SimuladorDuracion simulador;

    // ==================================================
    // GET /api/portal-estudiante/dashboard
    // ==================================================
    if (ruta == RUTA_DASHBOARD) {
        if (!usuario.tieneRol("Estudiante")) {
            throw AccesoDenegado("El dashboard personal es exclusivo para estudiantes.");
        }
        if (!usuario.tienePermiso("dashboard:estudiante")) {
            throw AccesoDenegado("No tienes permiso para consultar el dashboard del estudiante.");
        }
        const std::string rut = rutTitularAutenticado(usuario);
        return responder(http::status::ok, simulador.dashboardYAlertas(rut));
    }

    // ==================================================
    // GET /api/simulacion/duracion
    // ==================================================
    if (ruta == RUTA_SIMULACION) {
        if (!usuario.tienePermiso("trayectoria:ver")) {
            throw AccesoDenegado("No tienes permiso para consultar la trayectoria y simular duracion.");
        }

        const auto q = parsearConsulta(destino);
        std::string rutObjetivo;

        if (usuario.tieneRol("Estudiante")) {
            const std::string propio = rutTitularAutenticado(usuario);
            auto itRut = q.find("rut");
            if (itRut != q.end() && !itRut->second.empty()) {
                const std::string solicitado = ValidadorRut::normalizar(itRut->second);
                if (solicitado != propio) {
                    throw AccesoDenegado("Solo puedes ejecutar la simulacion de duracion sobre tu propio registro.");
                }
            }
            rutObjetivo = propio;
        } else if (usuario.tieneRol("Jefe de Carrera")) {
            auto itRut = q.find("rut");
            if (itRut == q.end() || itRut->second.empty()) {
                throw std::invalid_argument("Debes indicar el parametro rut del estudiante a simular.");
            }
            rutObjetivo = itRut->second;
        } else {
            throw AccesoDenegado(
                "La simulacion de duracion esta habilitada exclusivamente para Estudiantes y Jefatura de Carrera."
            );
        }

        ParametrosSimulacionDuracion params;
        params.maxCreditosSemestre = parsearEnteroOpcional(q, "max_creditos", 30, 10, 60);
        params.maxRamosSemestre = parsearEnteroOpcional(q, "max_ramos", 6, 1, 12);
        params.reprobacionesPeorCaso = parsearEnteroOpcional(q, "reprobaciones_peor", 1, 1, 3);

        if (auto itModo = q.find("modo_en_curso"); itModo != q.end() && !itModo->second.empty()) {
            const std::string& m = itModo->second;
            if (m != "riesgo" && m != "uno" && m != "todos") {
                throw std::invalid_argument("El parametro modo_en_curso debe ser 'riesgo', 'uno' o 'todos'.");
            }
            params.modoEnCursoPeor = m;
        }

        if (auto itRep = q.find("reprobados"); itRep != q.end() && !itRep->second.empty()) {
            params.ramosReprobadosSimulados = dividirComas(itRep->second);
        }

        return responder(http::status::ok, simulador.simularDuracion(rutObjetivo, params));
    }

    return responderError(http::status::not_found, "Ruta no encontrada.");
}

} // namespace

bool ControladorSimulacionEstudiante::puedeManejar(const std::string& ruta) const {
    return ruta == RUTA_SIMULACION || ruta == RUTA_DASHBOARD;
}

http::response<http::string_body> ControladorSimulacionEstudiante::manejar(
    const http::request<http::string_body>& req
) {
    try {
        return despacharSolicitud(req);
    } catch (const ErrorDeNegocio& e) {
        return responderError(codigoAStatus(e.codigoHttp()), e.mensaje());
    } catch (const std::invalid_argument& e) {
        return responderError(http::status::bad_request, e.what());
    } catch (const pqxx::broken_connection& e) {
        std::cerr << "[SimulacionEstudiante] Error de conexion BD: " << e.what() << "\n";
        return responderError(
            http::status::service_unavailable,
            "No fue posible conectar con PostgreSQL."
        );
    } catch (const std::exception& e) {
        std::cerr << "[SimulacionEstudiante] Error interno: " << e.what() << "\n";
        return responderError(
            http::status::internal_server_error,
            "Ocurrio un error interno al procesar la simulacion academica."
        );
    }
}
