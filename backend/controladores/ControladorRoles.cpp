#include "ControladorRoles.hpp"

#include "dominio/Excepciones.h"
#include "dominio/Permisos.h"
#include "dominio/PoliticaPermisos.h"
#include "http/PeticionBeast.hpp"
#include "servicios/AuditoriaRolService.h"
#include "servicios/RolService.h"
#include "util/Registro.h"

#include <nlohmann/json.hpp>

#include <charconv>
#include <map>
#include <string>
#include <system_error>

using nlohmann::json;


namespace {

using Respuesta = http::response<http::string_body>;
using Solicitud = http::request<http::string_body>;

const std::string RUTA_GESTION = "/api/roles/gestion";
const std::string RUTA_AUDITORIA = "/api/roles/auditoria";
const std::string PREFIJO = "/api/roles/";
const std::string SUFIJO = "/permisos";


// ==================================================
// RESPUESTAS HTTP
// ==================================================

Respuesta responder(
    http::status estado,
    const json& contenido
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

    res.body() = contenido.dump(
        -1,
        ' ',
        false,
        json::error_handler_t::replace
    );

    res.prepare_payload();

    return res;
}


Respuesta error(
    http::status estado,
    const std::string& mensaje
) {

    return responder(
        estado,
        {
            {"error", mensaje},
            {"detail", mensaje}
        }
    );
}


Respuesta metodoNoPermitido(const char* permitido) {

    auto res = error(
        http::status::method_not_allowed,
        "Metodo no permitido."
    );

    res.set(http::field::allow, permitido);

    return res;
}


// ==================================================
// RUTAS
// ==================================================

// Identificador de "/api/roles/{id}/permisos",
// o una cadena vacia si la ruta es otra.
std::string segmentoRol(const std::string& ruta) {

    if (
        ruta.size() <= PREFIJO.size() + SUFIJO.size() ||
        ruta.compare(0, PREFIJO.size(), PREFIJO) != 0 ||
        ruta.compare(
            ruta.size() - SUFIJO.size(),
            SUFIJO.size(),
            SUFIJO
        ) != 0
    ) {
        return "";
    }

    const std::string segmento = ruta.substr(
        PREFIJO.size(),
        ruta.size() - PREFIJO.size() - SUFIJO.size()
    );

    return segmento.find('/') == std::string::npos
        ? segmento
        : "";
}


int convertirId(const std::string& texto) {

    int valor = 0;

    const char* fin = texto.data() + texto.size();

    const auto resultado =
        std::from_chars(texto.data(), fin, valor);

    if (
        resultado.ec != std::errc{} ||
        resultado.ptr != fin ||
        valor <= 0
    ) {

        throw DatosInvalidos(
            "El identificador del rol debe ser "
            "un entero positivo."
        );
    }

    return valor;
}


// "a=1&b=x%20y" -> {a: "1", b: "x y"}. Una clave repetida o
// una secuencia % incompleta se rechazan.
std::map<std::string, std::string> parametrosConsulta(
    const Solicitud& req
) {

    const std::string destino(req.target());

    const auto inicio = destino.find('?');

    std::map<std::string, std::string> parametros;

    if (inicio == std::string::npos) {
        return parametros;
    }

    const auto decodificar = [](const std::string& texto) {

        std::string salida;

        for (std::size_t i = 0; i < texto.size(); ++i) {

            if (texto[i] == '+') {
                salida += ' ';
                continue;
            }

            if (texto[i] != '%') {
                salida += texto[i];
                continue;
            }

            int valor = 0;

            const char* desde = texto.data() + i + 1;

            if (
                i + 2 >= texto.size() ||
                std::from_chars(desde, desde + 2, valor, 16).ptr !=
                    desde + 2
            ) {
                throw DatosInvalidos(
                    "La consulta contiene un caracter mal codificado."
                );
            }

            salida += static_cast<char>(valor);
            i += 2;
        }

        return salida;
    };

    std::size_t posicion = inicio + 1;

    while (posicion < destino.size()) {

        auto fin = destino.find('&', posicion);

        if (fin == std::string::npos) {
            fin = destino.size();
        }

        const std::string par =
            destino.substr(posicion, fin - posicion);

        posicion = fin + 1;

        if (par.empty()) {
            continue;
        }

        const auto igual = par.find('=');

        const std::string clave = decodificar(par.substr(0, igual));

        const std::string valor = igual == std::string::npos
            ? ""
            : decodificar(par.substr(igual + 1));

        if (!parametros.emplace(clave, valor).second) {

            throw DatosInvalidos(
                "El parametro " + clave + " esta repetido."
            );
        }
    }

    return parametros;
}


// ==================================================
// AUTORIZACION
// ==================================================

Usuario exigirGestion(const PeticionBeast& peticion) {

    Usuario usuario = peticion.usuarioActual();

    if (usuario.debeCambiarContrasena()) {

        throw AccesoDenegado(
            "Debes cambiar tu contrasena provisional."
        );
    }

    if (
        !usuario.esAdministrador() ||
        !usuario.tienePermiso(
            PoliticaPermisos::GESTIONAR_ROLES
        )
    ) {

        throw AccesoDenegado(
            "No tienes permiso para modificar "
            "los permisos de los roles."
        );
    }

    return usuario;
}


// ==================================================
// DISTRIBUCION DE SOLICITUDES
// ==================================================

Respuesta distribuir(
    const Solicitud& req,
    const std::string& ruta
) {

    PeticionBeast peticion(req);

    const Usuario actor = exigirGestion(peticion);


    // GET /api/roles/gestion

    if (ruta == RUTA_GESTION) {

        if (req.method() != http::verb::get) {
            return metodoNoPermitido("GET");
        }

        return responder(
            http::status::ok,
            RolService().matrizEditable()
        );
    }


    // GET /api/roles/auditoria

    if (ruta == RUTA_AUDITORIA) {

        if (req.method() != http::verb::get) {
            return metodoNoPermitido("GET");
        }

        return responder(
            http::status::ok,
            AuditoriaRolService().consultar(
                parametrosConsulta(req)
            )
        );
    }


    // PUT /api/roles/{id}/permisos

    if (req.method() != http::verb::put) {
        return metodoNoPermitido("PUT");
    }

    const int idRol = convertirId(segmentoRol(ruta));

    CuerpoJson cuerpo = peticion.cuerpo();

    const auto permisos =
        cuerpo.listaTextos("permisos");

    const std::string version =
        cuerpo.texto("version");

    cuerpo.verificar();

    json resultado = RolService().actualizarPermisos(
        idRol,
        permisos,
        version,
        actor
    );

    resultado["mensaje"] =
        "Permisos del rol actualizados exitosamente";

    return responder(
        http::status::ok,
        resultado
    );
}

}


// ==================================================
// IMPLEMENTACION DEL CONTROLADOR
// ==================================================

bool ControladorRoles::puedeManejar(
    const std::string& ruta
) const {

    return ruta == RUTA_GESTION ||
        ruta == RUTA_AUDITORIA ||
        !segmentoRol(ruta).empty();
}


http::response<http::string_body>
ControladorRoles::manejar(
    const http::request<http::string_body>& req
) {

    const std::string ruta = rutaSinQuery(req);

    Respuesta res;

    try {

        res = distribuir(req, ruta);

    } catch (const ErrorValidacion& e) {

        json errores = json::array();

        for (const auto& detalle : e.detalles()) {

            errores.push_back({
                {"campo", detalle.campo},
                {"mensaje", detalle.mensaje}
            });
        }

        res = responder(
            http::status::unprocessable_entity,
            {
                {"detail", e.what()},
                {"error", e.what()},
                {"errores", errores}
            }
        );

    } catch (const ErrorDeNegocio& e) {

        res = error(
            static_cast<http::status>(e.codigoHttp()),
            e.mensaje()
        );

    } catch (const std::exception& e) {

        Registro::error(
            "ERROR NO CONTROLADO en "
            "ControladorRoles (" + ruta + "):",
            e.what()
        );

        res = error(
            http::status::internal_server_error,
            "Error interno del servidor"
        );
    }

    res.version(req.version());

    aplicarCors(res);

    return res;
}
