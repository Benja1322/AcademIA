#pragma once

#include "../core/IControlador.hpp"

#include "dominio/Excepciones.h"
#include "util/Registro.h"

#include <nlohmann/json.hpp>

#include <exception>
#include <string>


// Respuestas HTTP comunes de los controladores de simulacion
// e indicadores. El formato de error es el mismo que usan
// los demas controladores.

namespace RespuestaJson {

    using Respuesta = http::response<http::string_body>;
    using Solicitud = http::request<http::string_body>;


    inline Respuesta responder(
        http::status estado,
        const nlohmann::json& contenido
    ) {

        Respuesta res{estado, 11};

        res.set(
            http::field::content_type,
            "application/json; charset=utf-8"
        );

        res.set(http::field::cache_control, "no-store");

        res.body() = contenido.dump(
            -1,
            ' ',
            false,
            nlohmann::json::error_handler_t::replace
        );

        res.prepare_payload();

        return res;
    }


    inline Respuesta error(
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


    inline Respuesta metodoNoPermitido(
        const char* permitido
    ) {

        auto res = error(
            http::status::method_not_allowed,
            "Metodo no permitido."
        );

        res.set(http::field::allow, permitido);

        return res;
    }


    // Ejecutar un controlador y traducir sus excepciones.
    template <typename Distribuir>
    Respuesta ejecutar(
        const Solicitud& req,
        const std::string& nombre,
        Distribuir distribuir
    ) {

        Respuesta res;

        try {

            res = distribuir();

        } catch (const ErrorValidacion& e) {

            auto errores = nlohmann::json::array();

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

        } catch (const std::invalid_argument& e) {

            res = error(http::status::bad_request, e.what());

        } catch (const std::exception& e) {

            // La ruta se omite: puede contener un RUT.
            Registro::error(
                "ERROR NO CONTROLADO en " + nombre + ":",
                e.what()
            );

            res = error(
                http::status::internal_server_error,
                "Error interno del servidor"
            );
        }

        res.version(req.version());

        // ServidorHttp agrega las cabeceras CORS.
        return res;
    }
}
