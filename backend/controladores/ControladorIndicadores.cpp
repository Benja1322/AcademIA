#include "ControladorIndicadores.hpp"
#include "RespuestaJson.hpp"

#include "dominio/Excepciones.h"
#include "http/PeticionBeast.hpp"

#include "../indicadores/GestorIndicadores.hpp"
#include "../seguridad_academica/AlcanceCarrera.hpp"

#include <stdexcept>
#include <string>


using namespace RespuestaJson;


namespace {

const std::string RUTA_INSTITUCIONAL =
    "/api/indicadores/institucional";

const std::string RUTA_CARRERA =
    "/api/indicadores/carrera";


// Solo se admite "id_carrera=N" (opcional).
std::string extraerCarrera(const Solicitud& req) {

    const std::string destino(req.target());

    const auto posicion = destino.find('?');

    if (
        posicion == std::string::npos ||
        posicion + 1 == destino.size()
    ) {
        return "";
    }

    const std::string prefijo = "id_carrera=";

    const std::string consulta =
        destino.substr(posicion + 1);

    if (consulta.rfind(prefijo, 0) != 0) {

        throw std::invalid_argument(
            "Parametro de consulta no valido."
        );
    }

    return consulta.substr(prefijo.size());
}


// ==================================================
// DISTRIBUCION DE SOLICITUDES
// ==================================================

Respuesta distribuir(
    const Solicitud& req,
    const std::string& ruta
) {

    const Usuario usuario =
        PeticionBeast(req).usuarioActual();

    if (usuario.debeCambiarContrasena()) {

        throw AccesoDenegado(
            "Debes cambiar tu contrasena provisional."
        );
    }

    const bool rolValido = ruta == RUTA_INSTITUCIONAL
        ? usuario.esAdministrador()
        : usuario.tieneRol("Jefe de Carrera");

    if (!rolValido || !usuario.tienePermiso("reportes:ver")) {

        throw AccesoDenegado(
            "No tienes permiso para consultar "
            "estos indicadores."
        );
    }

    if (req.method() != http::verb::get) {
        return metodoNoPermitido("GET");
    }

    AlcanceCarrera alcance(usuario);

    alcance.restringir(extraerCarrera(req));

    // Un jefe sin carrera que tambien es docente no tiene
    // indicadores de carrera que consultar.
    if (alcance.limitado() && alcance.carreras().empty()) {

        throw AccesoDenegado(
            "Tu cuenta no tiene una carrera a cargo."
        );
    }

    return responder(
        http::status::ok,
        GestorIndicadores().consultar(alcance)
    );
}

}


// ==================================================
// IMPLEMENTACION DEL CONTROLADOR
// ==================================================

bool ControladorIndicadores::puedeManejar(
    const std::string& ruta
) const {

    return ruta == RUTA_INSTITUCIONAL || ruta == RUTA_CARRERA;
}


http::response<http::string_body>
ControladorIndicadores::manejar(
    const http::request<http::string_body>& req
) {

    return ejecutar(
        req,
        "ControladorIndicadores",
        [&] { return distribuir(req, rutaSinQuery(req)); }
    );
}
