#include "ControladorReportes.hpp"

#include "http/PeticionBeast.hpp"
#include "dominio/Excepciones.h"

#include "../reportes/RepositorioReportes.hpp"
#include "../util/ValidadorRut.hpp"
#include "../seguridad_academica/AlcanceCarrera.hpp"

#include <boost/beast.hpp>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>


namespace http = boost::beast::http;

using Json = nlohmann::json;


namespace {

using Respuesta = http::response<http::string_body>;
using Solicitud = http::request<http::string_body>;

const std::string PREFIJO = "/api/reportes";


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


// ==================================================
// AUTORIZACION
// ==================================================

bool esPersonal(const Usuario& usuario) {

    return usuario.esAdministrador() ||
        usuario.tieneRol("Docente") ||
        usuario.tieneRol("Jefe de Carrera");
}


// El administrador ve todos los cursos y la jefatura,
// los de su carrera (ver AlcanceCarrera).
bool veTodosLosCursos(const Usuario& usuario) {

    return usuario.esAdministrador() ||
        usuario.tieneRol("Jefe de Carrera");
}


std::string rutTitular(const Usuario& usuario) {

    if (!usuario.titular()) {

        throw AccesoDenegado(
            "La cuenta no tiene un titular asociado."
        );
    }

    const std::string rut =
        ValidadorRut::normalizar(
            usuario.titular()->rut()
        );

    if (!ValidadorRut::validar(rut)) {

        throw AccesoDenegado(
            "Titular de la cuenta no valido."
        );
    }

    return rut;
}


// ==================================================
// PARAMETROS
// ==================================================

int convertirId(
    const std::string& texto,
    const std::string& nombre
) {

    int valor = 0;

    const char* inicio = texto.data();

    const char* fin = inicio + texto.size();

    const auto resultado =
        std::from_chars(inicio, fin, valor);

    if (
        texto.empty() ||
        resultado.ec != std::errc{} ||
        resultado.ptr != fin ||
        valor <= 0
    ) {

        throw std::invalid_argument(
            "El parametro " + nombre +
            " debe ser un entero positivo."
        );
    }

    return valor;
}


// Separa "id_carrera=N" (opcional) del resto de la consulta.
std::string extraerCarrera(std::string& consulta) {

    const std::string prefijo = "id_carrera=";

    std::string resto;
    std::string carrera;

    std::size_t inicio = 0;

    while (inicio < consulta.size()) {

        const auto fin = std::min(
            consulta.find('&', inicio),
            consulta.size()
        );

        const std::string par =
            consulta.substr(inicio, fin - inicio);

        if (carrera.empty() && par.rfind(prefijo, 0) == 0) {

            carrera = par.substr(prefijo.size());

        } else {

            resto += (resto.empty() ? "" : "&") + par;
        }

        inicio = fin + 1;
    }

    // Sin id_carrera, la consulta se valida igual que antes.
    if (!carrera.empty()) {
        consulta = resto;
    }

    return carrera;
}


// Solo se admite "id_periodo=N" (opcional).
std::optional<int> extraerPeriodo(
    const std::string& consulta
) {

    if (consulta.empty()) {
        return std::nullopt;
    }

    const std::string prefijo = "id_periodo=";

    if (consulta.rfind(prefijo, 0) != 0) {

        throw std::invalid_argument(
            "Parametro de consulta no valido."
        );
    }

    const std::string valor =
        consulta.substr(prefijo.size());

    if (valor.empty()) {
        return std::nullopt;
    }

    return convertirId(valor, "id_periodo");
}


// ==================================================
// RESUMEN DEL ESTUDIANTE
// ==================================================

Json resumenEstudiante(const Json& asignaturas) {

    int aprobadas = 0;
    int reprobadas = 0;
    int retiradas = 0;
    int enCurso = 0;
    long long creditosAprobados = 0;
    double sumaPromedios = 0.0;
    int conPromedio = 0;

    for (const auto& fila : asignaturas) {

        const std::string estado =
            fila.value("estado_inscripcion", "");

        if (estado == "Aprobado") {

            ++aprobadas;

            if (fila["creditos"].is_number()) {
                creditosAprobados +=
                    fila["creditos"].get<long long>();
            }

        } else if (estado == "Reprobado") {

            ++reprobadas;

        } else if (estado == "Retirado") {

            ++retiradas;

        } else {

            ++enCurso;
        }

        if (
            estado != "Retirado" &&
            fila["promedio"].is_number()
        ) {

            sumaPromedios +=
                fila["promedio"].get<double>();

            ++conPromedio;
        }
    }

    Json promedio = nullptr;

    if (conPromedio > 0) {

        promedio =
            std::round(
                sumaPromedios / conPromedio * 100.0
            ) / 100.0;
    }

    return {
        {"asignaturas", asignaturas.size()},
        {"aprobadas", aprobadas},
        {"reprobadas", reprobadas},
        {"retiradas", retiradas},
        {"en_curso", enCurso},
        {"creditos_aprobados", creditosAprobados},
        {"promedio_general", promedio}
    };
}


// ==================================================
// DISTRIBUCION DE SOLICITUDES
// ==================================================

Respuesta distribuir(const Solicitud& req) {

    PeticionBeast peticion(req);

    Usuario usuario = peticion.usuarioActual();

    usuario.asegurarActivo();

    if (usuario.debeCambiarContrasena()) {

        throw AccesoDenegado(
            "Debes cambiar tu contrasena provisional."
        );
    }

    if (!usuario.tienePermiso("reportes:ver")) {

        throw AccesoDenegado(
            "No tienes permiso para consultar reportes."
        );
    }


    const std::string destino(
        req.target().data(),
        req.target().size()
    );

    const auto posicion = destino.find('?');

    const std::string ruta =
        destino.substr(0, posicion);

    std::string consulta =
        posicion == std::string::npos
            ? ""
            : destino.substr(posicion + 1);


    if (req.method() != http::verb::get) {

        auto res = error(
            http::status::method_not_allowed,
            "Metodo no permitido."
        );

        res.set(http::field::allow, "GET");

        return res;
    }

    RepositorioReportes repositorio;


    // ==============================================
    // GET /api/reportes/mi-reporte (estudiante)
    // ==============================================

    if (ruta == PREFIJO + "/mi-reporte") {

        if (!consulta.empty()) {

            throw std::invalid_argument(
                "Este endpoint no admite parametros."
            );
        }

        if (!usuario.tieneRol("Estudiante")) {

            throw AccesoDenegado(
                "Este reporte es exclusivo para estudiantes."
            );
        }

        const Json asignaturas =
            repositorio.asignaturasEstudiante(
                rutTitular(usuario)
            );

        return responder(
            http::status::ok,
            {
                {"resumen", resumenEstudiante(asignaturas)},
                {"asignaturas", asignaturas}
            }
        );
    }


    // Los demas reportes son del personal academico.

    if (!esPersonal(usuario)) {

        throw AccesoDenegado(
            "Los reportes por curso estan restringidos "
            "al personal academico."
        );
    }

    // Un docente solo ve los cursos que dicta.

    const std::optional<std::string> rutDocente =
        veTodosLosCursos(usuario)
            ? std::nullopt
            : std::optional<std::string>(
                  rutTitular(usuario)
              );


    // Un jefe solo ve su carrera y a sus estudiantes.
    AlcanceCarrera alcanceCarrera(usuario);

    // Filtro opcional del jefe y del Administrador.
    if (ruta == PREFIJO + "/resumen") {
        alcanceCarrera.restringir(extraerCarrera(consulta));
    }

    const AlcanceReporte alcance{
        alcanceCarrera.parametroCarreras(),
        alcanceCarrera.parametroDocente()
    };


    // ==============================================
    // GET /api/reportes/resumen[?id_periodo=N]
    // ==============================================

    if (ruta == PREFIJO + "/resumen") {

        const std::optional<int> idPeriodo =
            extraerPeriodo(consulta);

        Json cursos =
            repositorio.resumenCursos(
                idPeriodo,
                rutDocente,
                alcance
            );

        for (auto& curso : cursos) {
            curso.erase("rut_funcionario");
        }

        return responder(
            http::status::ok,
            {
                {"periodos", repositorio.periodos()},
                {
                    "id_periodo",
                    idPeriodo
                        ? Json(*idPeriodo)
                        : Json(nullptr)
                },
                {
                    "alcance",
                    rutDocente
                        ? "docente"
                        : alcanceCarrera.limitado()
                            ? "carrera"
                            : "institucional"
                },
                {
                    "totales",
                    repositorio.totales(
                        idPeriodo,
                        rutDocente,
                        alcance
                    )
                },
                {"cursos", cursos}
            }
        );
    }


    // ==============================================
    // GET /api/reportes/cursos/{id}
    // ==============================================

    const std::string prefijoCurso =
        PREFIJO + "/cursos/";

    if (ruta.rfind(prefijoCurso, 0) == 0) {

        if (!consulta.empty()) {

            throw std::invalid_argument(
                "Este endpoint no admite parametros."
            );
        }

        const int idCurso = convertirId(
            ruta.substr(prefijoCurso.size()),
            "id_curso"
        );

        alcanceCarrera.exigirLecturaCurso(
            std::to_string(idCurso)
        );

        auto curso = repositorio.curso(idCurso, alcance);

        if (!curso.has_value()) {

            return error(
                http::status::not_found,
                "El curso solicitado no existe."
            );
        }

        if (
            rutDocente.has_value() &&
            ValidadorRut::normalizar(
                curso->value("rut_funcionario", "")
            ) != *rutDocente
        ) {

            throw AccesoDenegado(
                "Solo puedes consultar reportes "
                "de los cursos que dictas."
            );
        }

        curso->erase("rut_funcionario");

        return responder(
            http::status::ok,
            {
                {"curso", *curso},
                {
                    "evaluaciones",
                    repositorio.evaluacionesCurso(
                        idCurso,
                        alcance
                    )
                },
                {
                    "estudiantes",
                    repositorio.estudiantesCurso(
                        idCurso,
                        alcance
                    )
                }
            }
        );
    }


    return error(
        http::status::not_found,
        "Reporte no encontrado."
    );
}

}


// ==================================================
// IMPLEMENTACION DEL CONTROLADOR
// ==================================================

bool ControladorReportes::puedeManejar(
    const std::string& ruta
) const {

    const std::string base =
        ruta.substr(0, ruta.find('?'));

    return base == PREFIJO ||
        base.rfind(PREFIJO + "/", 0) == 0;
}


http::response<http::string_body>
ControladorReportes::manejar(
    const http::request<http::string_body>& req
) {

    Respuesta res;

    try {

        res = distribuir(req);

    } catch (const ErrorDeNegocio& e) {

        res = error(
            static_cast<http::status>(e.codigoHttp()),
            e.mensaje()
        );

    } catch (const pqxx::broken_connection&) {

        std::cerr
            << "Base de datos no disponible "
            << "en el modulo de reportes.\n";

        res = error(
            http::status::service_unavailable,
            "Base de datos no disponible."
        );

    } catch (const pqxx::sql_error& e) {

        std::cerr
            << "Error SQL en el modulo de reportes: "
            << e.what() << "\n";

        res = error(
            http::status::internal_server_error,
            "Error interno de base de datos."
        );

    } catch (const std::invalid_argument& e) {

        res = error(
            http::status::bad_request,
            e.what()
        );

    } catch (const std::exception& e) {

        std::cerr
            << "Error interno del controlador "
            << "de reportes: " << e.what() << "\n";

        res = error(
            http::status::internal_server_error,
            "Error interno del servidor."
        );
    }

    res.version(req.version());

    aplicarCors(res);

    return res;
}
