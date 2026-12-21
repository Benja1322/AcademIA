#include "ControladorSimulacion.hpp"
#include "RespuestaJson.hpp"

#include "dominio/Excepciones.h"
#include "dominio/PoliticaPermisos.h"
#include "http/PeticionBeast.hpp"

#include "../seguridad_academica/AlcanceCarrera.hpp"
#include "../simulacion/GestorSimulacion.hpp"
#include "../util/ValidadorRut.hpp"

#include <limits>
#include <optional>
#include <string>


using namespace RespuestaJson;


namespace {

const std::string PREFIJO = "/api/simulacion/";


// ==================================================
// AUTORIZACION
// ==================================================

void exigirAcceso(
    const Usuario& usuario,
    const std::string& rut
) {

    if (usuario.debeCambiarContrasena()) {

        throw AccesoDenegado(
            "Debes cambiar tu contrasena provisional."
        );
    }

    if (!usuario.tienePermiso(PoliticaPermisos::VER_SIMULACION)) {

        throw AccesoDenegado(
            "No tienes permiso para usar la simulacion."
        );
    }

    if (usuario.esAdministrador()) {
        return;
    }

    if (usuario.tieneRol("Jefe de Carrera")) {

        AlcanceCarrera(usuario).exigirEstudiante(rut);

        return;
    }

    if (
        !usuario.tieneRol("Estudiante") ||
        !usuario.titular() ||
        ValidadorRut::normalizar(
            usuario.titular()->rut()
        ) != rut
    ) {

        throw AccesoDenegado(
            "Solo puedes simular tu propia malla."
        );
    }
}


// ==================================================
// DISTRIBUCION DE SOLICITUDES
// ==================================================

Respuesta distribuir(
    const Solicitud& req,
    const std::string& ruta
) {

    PeticionBeast peticion(req);

    const Usuario usuario = peticion.usuarioActual();

    const std::string resto = ruta.substr(PREFIJO.size());

    const auto barra = resto.find('/');

    const std::string operacion =
        barra == std::string::npos
            ? ""
            : resto.substr(barra + 1);

    if (operacion != "malla" && operacion != "proyeccion") {

        return error(
            http::status::not_found,
            "Ruta de simulacion no encontrada."
        );
    }

    const std::string rut =
        ValidadorRut::normalizar(resto.substr(0, barra));

    if (!ValidadorRut::validar(rut)) {
        throw DatosInvalidos("RUT invalido.");
    }

    exigirAcceso(usuario, rut);

    GestorSimulacion gestor;

    // GET /api/simulacion/{rut}/malla

    if (operacion == "malla") {

        if (req.method() != http::verb::get) {
            return metodoNoPermitido("GET");
        }

        return responder(
            http::status::ok,
            gestor.consultarMalla(rut)
        );
    }

    // POST /api/simulacion/{rut}/proyeccion

    if (req.method() != http::verb::post) {
        return metodoNoPermitido("POST");
    }

    std::optional<int> maxCreditos;
    std::optional<std::string> escenario;

    // El cuerpo es opcional.
    if (!req.body().empty()) {

        CuerpoJson cuerpo = peticion.cuerpo();

        // Un valor ausente se distingue de uno fuera de rango.
        constexpr int AUSENTE =
            std::numeric_limits<int>::min();

        const int valor =
            cuerpo.entero("max_creditos", AUSENTE);

        escenario = cuerpo.textoOpcional("escenario");

        cuerpo.verificar();

        if (valor != AUSENTE) {
            maxCreditos = valor;
        }
    }

    return responder(
        http::status::ok,
        gestor.proyectar(rut, maxCreditos, escenario)
    );
}

}


// ==================================================
// IMPLEMENTACION DEL CONTROLADOR
// ==================================================

bool ControladorSimulacion::puedeManejar(
    const std::string& ruta
) const {

    return ruta.rfind(PREFIJO, 0) == 0;
}


http::response<http::string_body>
ControladorSimulacion::manejar(
    const http::request<http::string_body>& req
) {

    return ejecutar(
        req,
        "ControladorSimulacion",
        [&] { return distribuir(req, rutaSinQuery(req)); }
    );
}
