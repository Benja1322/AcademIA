
#include "ControladorPredictivo.hpp"

#include "http/PeticionBeast.hpp"
#include "dominio/Excepciones.h"

#include "../predictivo/GestorPredictivo.hpp"
#include "../util/ValidadorRut.hpp"
#include "../seguridad_academica/AlcanceCarrera.hpp"

#include <boost/beast.hpp>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include <string>
#include <stdexcept>
#include <iostream>
#include <limits>
#include <charconv>
#include <system_error>


namespace http = boost::beast::http;

using Json = nlohmann::json;


namespace {

using Respuesta = http::response<http::string_body>;
using Solicitud = http::request<http::string_body>;


// ==================================================
// RESPUESTAS HTTP
// ==================================================

Respuesta responder(
    http::status estado,
    const Json& contenido
) {

    Respuesta res{estado, 11};

    res.set(
        http::field::content_type,
        "application/json; charset=utf-8"
    );

    res.set(
        http::field::cache_control,
        "no-store"
    );

    res.body() = contenido.dump();

    res.prepare_payload();

    return res;
}


Respuesta error(
    http::status estado,
    const std::string& mensaje,
    const std::string& codigo = ""
) {

    Json contenido = {
        {"error", mensaje},
        {"detail", mensaje}
    };

    if (!codigo.empty()) {

        contenido["codigo"] = codigo;
    }

    return responder(
        estado,
        contenido
    );
}


// ==================================================
// AUTORIZACION
// ==================================================

void exigirPermiso(
    const Usuario& usuario,
    const std::string& permiso
) {

    if (!usuario.tienePermiso(permiso)) {

        throw AccesoDenegado(
            "No tienes permiso para esta operacion."
        );
    }
}


bool esPersonal(const Usuario& usuario) {
    return usuario.esAdministrador() ||
        usuario.tieneRol("Docente") ||
        usuario.tieneRol("Jefe de Carrera");
}


void exigirAdministrador(
    const Usuario& usuario
) {

    if (!esPersonal(usuario)) {

        throw AccesoDenegado(
            "El modulo predictivo se encuentra "
            "restringido al administrador."
        );
    }
}


// ==================================================
// PROCESAMIENTO DE RUTAS
// ==================================================

std::string extraerRuta(
    const std::string& destino
) {

    return destino.substr(
        0,
        destino.find('?')
    );
}


bool perteneceAlModulo(
    const std::string& ruta
) {

    return

        ruta == "/api/predictivo" ||

        ruta.rfind(
            "/api/predictivo/",
            0
        ) == 0 ||

        ruta == "/api/recomendaciones" ||

        ruta.rfind(
            "/api/recomendaciones/",
            0
        ) == 0;
}


bool esRutaRecomendaciones(
    const std::string& ruta
) {

    return ruta.rfind(
        "/api/recomendaciones",
        0
    ) == 0;
}


// ==================================================
// VALIDACION DE PARAMETROS
// ==================================================

void exigirSinParametros(
    const std::string& destino
) {

    if (
        destino.find('?') !=
        std::string::npos
    ) {

        throw std::invalid_argument(
            "Este endpoint no admite parametros."
        );
    }
}


std::string extraerIdInscripcion(
    const std::string& destino
) {

    const auto posicion =
        destino.find('?');

    if (posicion == std::string::npos) {

        throw std::invalid_argument(
            "El parametro id_inscripcion es obligatorio."
        );
    }

    const std::string consulta =
        destino.substr(posicion + 1);

    const std::string prefijo =
        "id_inscripcion=";

    if (
        consulta.rfind(prefijo, 0) != 0
    ) {

        throw std::invalid_argument(
            "Parametro de consulta no valido."
        );
    }

    const std::string identificador =
        consulta.substr(prefijo.size());

    if (identificador.empty()) {

        throw std::invalid_argument(
            "El identificador de inscripcion "
            "es obligatorio."
        );
    }

    // Solamente se permiten digitos ASCII.

    for (const char caracter : identificador) {

        if (
            caracter < '0' ||
            caracter > '9'
        ) {

            throw std::invalid_argument(
                "El identificador de inscripcion "
                "debe ser un entero positivo."
            );
        }
    }

    int valor = 0;

    const char* inicio =
        identificador.data();

    const char* fin =
        inicio + identificador.size();

    const auto resultado =
        std::from_chars(
            inicio,
            fin,
            valor
        );

    if (

        resultado.ec != std::errc{} ||

        resultado.ptr != fin ||

        valor <= 0

    ) {

        throw std::invalid_argument(
            "El identificador de inscripcion "
            "se encuentra fuera del rango permitido."
        );
    }

    return std::to_string(valor);
}


// ==================================================
// TRADUCCION DE ERRORES PREDICTIVOS
// ==================================================

Respuesta traducirErrorPredictivo(
    const ErrorGestorPredictivo& excepcion
) {

    switch (excepcion.codigo()) {

        case CodigoErrorPredictivo::
            INSCRIPCION_NO_ENCONTRADA:

            return error(
                http::status::not_found,
                excepcion.what(),
                "INSCRIPCION_NO_ENCONTRADA"
            );


        case CodigoErrorPredictivo::
            CURSO_CERRADO:

            return error(
                http::status::conflict,
                excepcion.what(),
                "CURSO_CERRADO"
            );


        case CodigoErrorPredictivo::
            INSCRIPCION_RETIRADA:

            return error(
                http::status::conflict,
                excepcion.what(),
                "INSCRIPCION_RETIRADA"
            );


        case CodigoErrorPredictivo::
            RESULTADO_ACADEMICO_DEFINITIVO:

            return error(
                http::status::conflict,
                excepcion.what(),
                "RESULTADO_ACADEMICO_DEFINITIVO"
            );


        case CodigoErrorPredictivo::
            PERIODO_NO_INICIADO:

            return error(
                http::status::conflict,
                excepcion.what(),
                "PERIODO_NO_INICIADO"
            );


        case CodigoErrorPredictivo::
            CORTE_NO_COMPLETADO:

            return error(
                http::status::conflict,
                excepcion.what(),
                "CORTE_NO_COMPLETADO"
            );


        case CodigoErrorPredictivo::
            INSCRIPCION_POSTERIOR_AL_CORTE:

            return error(
                http::status::conflict,
                excepcion.what(),
                "INSCRIPCION_POSTERIOR_AL_CORTE"
            );


        case CodigoErrorPredictivo::
            SERVICIO_NO_DISPONIBLE:

            return error(
                http::status::service_unavailable,
                excepcion.what(),
                "SERVICIO_NO_DISPONIBLE"
            );


        case CodigoErrorPredictivo::
            RESPUESTA_INVALIDA:

            return error(
                http::status::bad_gateway,
                excepcion.what(),
                "RESPUESTA_INVALIDA"
            );


        case CodigoErrorPredictivo::
            RECOMENDACIONES_NO_DISPONIBLES:

            return error(
                http::status::service_unavailable,
                excepcion.what(),
                "RECOMENDACIONES_NO_DISPONIBLES"
            );
    }

    return error(
        http::status::internal_server_error,
        "Error interno del modulo predictivo.",
        "ERROR_INTERNO"
    );
}


// ==================================================
// RECOMENDACIONES ACADEMICAS (POR REGLAS)
// ==================================================

std::string rutTitular(
    const Usuario& usuario
) {

    if (!usuario.titular()) {

        return "";
    }

    return ValidadorRut::normalizar(
        usuario.titular()->rut()
    );
}


// Administrador: cualquier inscripcion.
// Jefatura: estudiantes de su carrera.
// Docente: solo cursos que dicta.
// Estudiante: solo sus propias inscripciones.

void autorizarInscripcion(
    const Usuario& usuario,
    const DatosPredictivos& datos
) {

    if (usuario.esAdministrador()) {
        return;
    }

    if (usuario.tieneRol("Jefe de Carrera")) {

        AlcanceCarrera(usuario).exigirInscripcion(
            datos.idInscripcion
        );

        return;
    }

    const std::string rut =
        rutTitular(usuario);

    if (usuario.tieneRol("Docente")) {

        if (
            !rut.empty() &&
            rut == ValidadorRut::normalizar(
                datos.rutDocente
            )
        ) {

            return;
        }

        throw AccesoDenegado(
            "Solo puedes consultar recomendaciones "
            "de los cursos que dictas."
        );
    }

    if (
        usuario.tieneRol("Estudiante") &&
        !rut.empty() &&
        rut == ValidadorRut::normalizar(
            datos.rutEstudiante
        )
    ) {

        return;
    }

    throw AccesoDenegado(
        "No puedes consultar recomendaciones "
        "de otro estudiante."
    );
}


Respuesta distribuirRecomendaciones(
    const Solicitud& req,
    const Usuario& usuario,
    const std::string& destino,
    const std::string& ruta
) {

    exigirPermiso(
        usuario,
        "recomendaciones:ver"
    );

    const bool personal =
        esPersonal(usuario);

    // Fuera del personal academico, solo quien
    // puede generar recomendaciones (estudiante).

    if (!personal) {

        exigirPermiso(
            usuario,
            "recomendaciones:generar"
        );
    }


    if (
        ruta != "/api/recomendaciones/salud" &&
        ruta != "/api/recomendaciones/generar"
    ) {

        return error(
            http::status::not_found,
            "Ruta de recomendaciones no encontrada.",
            "RUTA_NO_ENCONTRADA"
        );
    }

    if (req.method() != http::verb::get) {

        auto res = error(
            http::status::method_not_allowed,
            "Metodo no permitido.",
            "METODO_NO_PERMITIDO"
        );

        res.set(
            http::field::allow,
            "GET"
        );

        return res;
    }

    if (!req.body().empty()) {

        throw std::invalid_argument(
            "La solicitud no admite cuerpo."
        );
    }

    GestorPredictivo gestor;


    // GET /api/recomendaciones/salud

    if (ruta == "/api/recomendaciones/salud") {

        exigirSinParametros(destino);

        Json salud = gestor.consultarSalud();

        salud["audiencia"] =
            personal ? "personal" : "estudiante";

        return responder(
            http::status::ok,
            salud
        );
    }


    // GET /api/recomendaciones/generar
    //     ?id_inscripcion=...

    const std::string idInscripcion =
        extraerIdInscripcion(destino);

    const Json resultado =
        gestor.obtenerRecomendaciones(

            idInscripcion,

            [&usuario](const DatosPredictivos& datos) {
                autorizarInscripcion(usuario, datos);
            },

            !personal
        );

    return responder(
        http::status::ok,
        resultado
    );
}


// ==================================================
// DISTRIBUCION DE SOLICITUDES
// ==================================================

Respuesta distribuir(
    const Solicitud& req
) {

    // Autenticacion mediante la infraestructura
    // existente de AcademIA.

    PeticionBeast peticion(req);

    Usuario usuario =
        peticion.usuarioActual();

    usuario.asegurarActivo();


    // Bloquear cuentas con contrasena provisional.

    if (usuario.debeCambiarContrasena()) {

        throw AccesoDenegado(
            "Debes cambiar tu contrasena provisional."
        );
    }


    const std::string destino(
        req.target().data(),
        req.target().size()
    );

    const std::string ruta =
        extraerRuta(destino);


    // Modulo de recomendaciones academicas.

    if (esRutaRecomendaciones(ruta)) {

        return distribuirRecomendaciones(
            req,
            usuario,
            destino,
            ruta
        );
    }


    // Restriccion inicial del modulo.

    exigirAdministrador(usuario);

    exigirPermiso(
        usuario,
        "predicciones:ver"
    );


    // Validar que el endpoint exista.

    if (

        ruta != "/api/predictivo/salud" &&

        ruta != "/api/predictivo/modelo" &&

        ruta != "/api/predictivo/prediccion"

    ) {

        return error(
            http::status::not_found,
            "Ruta predictiva no encontrada.",
            "RUTA_NO_ENCONTRADA"
        );
    }


    // Los endpoints implementados solamente
    // admiten solicitudes GET.

    if (req.method() != http::verb::get) {

        auto res = error(
            http::status::method_not_allowed,
            "Metodo no permitido.",
            "METODO_NO_PERMITIDO"
        );

        res.set(
            http::field::allow,
            "GET"
        );

        return res;
    }


    // No se admiten cuerpos en estas solicitudes.

    if (!req.body().empty()) {

        throw std::invalid_argument(
            "La solicitud no admite cuerpo."
        );
    }


    GestorPredictivo gestor;


    // ==============================================
    // GET /api/predictivo/salud
    // ==============================================

    if (ruta == "/api/predictivo/salud") {

        exigirSinParametros(destino);

        return responder(
            http::status::ok,
            gestor.consultarSalud()
        );
    }


    // ==============================================
    // GET /api/predictivo/modelo
    // ==============================================

    if (ruta == "/api/predictivo/modelo") {

        exigirSinParametros(destino);

        return responder(
            http::status::ok,
            gestor.consultarModelo()
        );
    }


    // ==============================================
    // GET /api/predictivo/prediccion
    //     ?id_inscripcion=...
    // ==============================================

    if (ruta == "/api/predictivo/prediccion") {

        exigirPermiso(
            usuario,
            "predicciones:generar"
        );

        const std::string idInscripcion =
            extraerIdInscripcion(destino);

        // Solo restringe al Jefe de Carrera.
        AlcanceCarrera(usuario).exigirInscripcion(
            idInscripcion
        );

        const Json resultado =
            gestor.obtenerPrediccion(
                idInscripcion
            );

        return responder(
            http::status::ok,
            resultado
        );
    }


    return error(
        http::status::not_found,
        "Ruta predictiva no encontrada.",
        "RUTA_NO_ENCONTRADA"
    );
}

}


// ==================================================
// IMPLEMENTACION DEL CONTROLADOR
// ==================================================

bool ControladorPredictivo::puedeManejar(
    const std::string& ruta
) const {

    return perteneceAlModulo(
        extraerRuta(ruta)
    );
}


http::response<http::string_body>
ControladorPredictivo::manejar(

    const http::request<
        http::string_body
    >& req

) {

    Respuesta res;

    try {

        res = distribuir(req);


    } catch (
        const ErrorGestorPredictivo& e
    ) {

        res = traducirErrorPredictivo(e);


    } catch (
        const ErrorDeNegocio& e
    ) {

        res = error(

            static_cast<http::status>(
                e.codigoHttp()
            ),

            e.mensaje()
        );


    } catch (
        const pqxx::broken_connection&
    ) {

        std::cerr
            << "Base de datos no disponible "
            << "en el modulo predictivo.\n";

        res = error(
            http::status::service_unavailable,
            "Base de datos no disponible.",
            "BASE_DATOS_NO_DISPONIBLE"
        );


    } catch (
        const pqxx::sql_error&
    ) {

        std::cerr
            << "Error SQL en el modulo predictivo.\n";

        res = error(
            http::status::internal_server_error,
            "Error interno de base de datos.",
            "ERROR_BASE_DATOS"
        );


    } catch (
        const std::invalid_argument& e
    ) {

        res = error(
            http::status::bad_request,
            e.what(),
            "SOLICITUD_INVALIDA"
        );


    } catch (
        const std::exception&
    ) {

        std::cerr
            << "Error interno del controlador "
            << "predictivo.\n";

        res = error(
            http::status::internal_server_error,
            "Error interno del servidor.",
            "ERROR_INTERNO"
        );
    }


    res.version(req.version());

    aplicarCors(res);

    return res;
}
