#include "ControladorEstudiantesAcademico.hpp"

#include "http/PeticionBeast.hpp"
#include "dominio/Excepciones.h"

#include "../gestores/GestorEstudiantes.hpp"
#include "../academico/GestorAcademico.hpp"
#include "../academico/GestorCatalogos.hpp"
#include "../database/ConexionPostgreSQL.hpp"
#include "../util/ValidadorRut.hpp"
#include "../seguridad_academica/AlcanceCarrera.hpp"

#include <boost/beast.hpp>
#include <boost/json.hpp>

#include <string>
#include <vector>
#include <optional>
#include <map>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <limits>
#include <charconv>
#include <cstdint>
#include <system_error>
#include <utility>

namespace http = boost::beast::http;
namespace json = boost::json;

namespace {

using Solicitud = http::request<http::string_body>;
using Respuesta = http::response<http::string_body>;


// ==================================================
// RESPUESTAS HTTP
// ==================================================

Respuesta responder(
    http::status estado,
    const json::value& datos
) {
    Respuesta respuesta{estado, 11};

    respuesta.set(
        http::field::content_type,
        "application/json; charset=utf-8"
    );

    respuesta.set(
        http::field::cache_control,
        "no-store"
    );

    respuesta.body() = json::serialize(datos);
    respuesta.prepare_payload();

    return respuesta;
}


Respuesta error(
    http::status estado,
    const std::string& mensaje
) {
    return responder(
        estado,
        json::object{
            {"error", mensaje},
            {"detail", mensaje}
        }
    );
}


Respuesta resultadoOperacion(
    bool correcto,
    const std::string& mensaje,
    http::status estado = http::status::ok
) {
    if (!correcto) {
        return error(
            http::status::conflict,
            "Operacion no realizada. Verifique los datos "
            "y las restricciones academicas."
        );
    }

    return responder(
        estado,
        json::object{
            {"mensaje", mensaje}
        }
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
            "No tienes permisos para realizar esta operacion."
        );
    }
}


bool esPersonal(const Usuario& usuario) {
    return usuario.esAdministrador() ||
        usuario.tieneRol("Docente") ||
        usuario.tieneRol("Jefe de Carrera");
}


// Operaciones de gestion: personal academico.
// El permiso especifico se valida antes con exigirPermiso.
void exigirAdministrador(
    const Usuario& usuario
) {
    if (!esPersonal(usuario)) {
        throw AccesoDenegado(
            "Operacion restringida al personal academico."
        );
    }
}


void exigirAccesoEstudiante(
    const Usuario& usuario,
    const std::string& rut,
    const std::string& permiso
) {
    exigirPermiso(usuario, permiso);

    if (esPersonal(usuario)) {

        // Solo restringe al Jefe de Carrera.
        AlcanceCarrera(usuario)
            .exigirEstudianteOSinMalla(rut);

        return;
    }

    if (
        usuario.tieneRol("Estudiante") &&
        usuario.titular() &&
        ValidadorRut::normalizar(
            usuario.titular()->rut()
        ) == rut
    ) {
        return;
    }

    throw AccesoDenegado(
        "No tienes acceso a este registro academico."
    );
}


// Limita las listas a las carreras del jefe. Para los
// demas roles devuelve la lista sin cambios.

template <typename T>
std::vector<T> limitarLista(
    const Usuario& usuario,
    std::vector<T> lista,
    std::string T::* idCarrera
) {

    const AlcanceCarrera alcance(usuario);

    if (!alcance.limitado()) {
        return lista;
    }

    return filtrarPorAlcance(
        std::move(lista),
        alcance.carreras(),
        idCarrera
    );
}


// ==================================================
// LECTURA DE JSON
// ==================================================

json::object cuerpo(const Solicitud& req) {
    boost::system::error_code ec;

    auto valor = json::parse(req.body(), ec);

    if (ec || !valor.is_object()) {
        throw std::invalid_argument(
            "El cuerpo debe contener un objeto JSON valido."
        );
    }

    return valor.as_object();
}


std::string texto(
    const json::object& objeto,
    const char* clave
) {
    const auto* valor = objeto.if_contains(clave);

    if (!valor || !valor->is_string()) {
        throw std::invalid_argument(
            std::string("Campo de texto requerido: ") + clave
        );
    }

    std::string resultado(valor->as_string());

    if (resultado.find('\0') != std::string::npos) {
        throw std::invalid_argument(
            "Campo con caracteres invalidos."
        );
    }

    return resultado;
}


std::optional<std::string> textoOpcional(
    const json::object& objeto,
    const char* clave
) {
    const auto* valor = objeto.if_contains(clave);

    if (!valor || valor->is_null()) {
        return std::nullopt;
    }

    return texto(objeto, clave);
}


int numero(
    const json::object& objeto,
    const char* clave
) {
    const auto* valor = objeto.if_contains(clave);

    if (!valor || !valor->is_int64()) {
        throw std::invalid_argument(
            std::string("Campo entero requerido: ") + clave
        );
    }

    const auto n = valor->as_int64();

    if (
        n < std::numeric_limits<int>::min() ||
        n > std::numeric_limits<int>::max()
    ) {
        throw std::invalid_argument(
            "Numero fuera de rango."
        );
    }

    return static_cast<int>(n);
}


bool booleano(
    const json::object& objeto,
    const char* clave
) {
    const auto* valor = objeto.if_contains(clave);

    if (!valor || !valor->is_bool()) {
        throw std::invalid_argument(
            std::string("Campo booleano requerido: ") + clave
        );
    }

    return valor->as_bool();
}


json::value opcional(
    const std::optional<std::string>& valor
) {
    if (valor.has_value()) {
        return json::value(*valor);
    }

    return json::value(nullptr);
}


// ==================================================
// PROCESAMIENTO DE RUTAS
// ==================================================

int hexadecimal(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }

    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }

    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    return -1;
}


std::string decodificar(
    const std::string& entrada,
    bool esConsulta = false
) {
    std::string salida;

    for (std::size_t i = 0; i < entrada.size(); ++i) {

        char c = entrada[i];

        if (c == '%') {

            if (i + 2 >= entrada.size()) {
                throw std::invalid_argument(
                    "Codificacion URL invalida."
                );
            }

            int a = hexadecimal(entrada[i + 1]);
            int b = hexadecimal(entrada[i + 2]);

            if (a < 0 || b < 0) {
                throw std::invalid_argument(
                    "Codificacion URL invalida."
                );
            }

            c = static_cast<char>(a * 16 + b);
            i += 2;

        } else if (c == '+' && esConsulta) {
            c = ' ';
        }

        if (
            static_cast<unsigned char>(c) < 32 ||
            c == 127 ||
            (!esConsulta && (c == '/' || c == '\\'))
        ) {
            throw std::invalid_argument(
                "Caracter invalido en la URL."
            );
        }

        salida += c;
    }

    return salida;
}


std::vector<std::string> segmentos(
    const std::string& ruta
) {
    std::vector<std::string> partes;

    std::istringstream entrada(ruta);
    std::string parte;

    while (std::getline(entrada, parte, '/')) {
        if (!parte.empty()) {
            partes.push_back(
                decodificar(parte)
            );
        }
    }

    return partes;
}


std::map<std::string, std::string> consulta(
    const std::string& destino
) {
    std::map<std::string, std::string> parametros;

    const auto posicion = destino.find('?');

    if (posicion == std::string::npos) {
        return parametros;
    }

    std::istringstream entrada(
        destino.substr(posicion + 1)
    );

    std::string par;

    while (std::getline(entrada, par, '&')) {

        const auto igual = par.find('=');

        const auto clave = decodificar(
            par.substr(0, igual),
            true
        );

        const auto valor =
            igual == std::string::npos
                ? ""
                : decodificar(
                    par.substr(igual + 1),
                    true
                );

        parametros[clave] = valor;
    }

    return parametros;
}


std::string parametro(
    const std::map<std::string, std::string>& parametros,
    const std::string& clave
) {
    const auto it = parametros.find(clave);

    return it == parametros.end()
        ? ""
        : it->second;
}


std::size_t obtenerPagina(
    const std::string& valor
) {
    if (valor.empty()) {
        return 1;
    }

    unsigned int pagina = 0;

    const auto resultado = std::from_chars(
        valor.data(),
        valor.data() + valor.size(),
        pagina
    );

    if (
        resultado.ec != std::errc{} ||
        resultado.ptr != valor.data() + valor.size() ||
        pagina < 1 ||
        pagina > 100000
    ) {
        throw std::invalid_argument(
            "Numero de pagina invalido."
        );
    }

    return pagina;
}


// ==================================================
// SERIALIZACION DE FACULTADES
// ==================================================

json::object serializar(
    const FacultadAcademica& x
) {
    return {
        {"id_facultad", x.id},
        {"nombre", x.nombre},
        {"estado", x.estado}
    };
}


// ==================================================
// SERIALIZACION DE CARRERAS
// ==================================================

json::object serializar(
    const CarreraAcademica& x
) {
    return {
        {"id_carrera", x.id},
        {"nombre", x.nombre},
        {"nombre_carrera", x.nombre},
        {"id_facultad", x.idFacultad},
        {"nombre_facultad", x.nombreFacultad},
        {"estado", x.estado}
    };
}


// ==================================================
// SERIALIZACION DE ASIGNATURAS
// ==================================================

json::object serializar(
    const Asignatura& x
) {
    return {
        {"id_asignatura", x.idAsignatura},
        {"nombre", x.nombre},
        {"creditos", x.creditos}
    };
}


// ==================================================
// SERIALIZACION DE MALLAS CURRICULARES
// ==================================================

json::object serializar(
    const MallaCurricular& x
) {
    return {
        {"id_malla", x.idMalla},
        {"id_carrera", x.idCarrera},
        {"nombre_carrera", x.nombreCarrera},
        {"nombre", x.nombre},
        {"anio_vigencia", x.anioVigencia},
        {"cantidad_semestres", x.cantidadSemestres},
        {"estado", x.estado}
    };
}


// ==================================================
// SERIALIZACION DE RAMOS
// ==================================================

json::object serializar(
    const RamoMalla& x
) {
    return {
        {"id_ramo", x.idRamo},
        {"id_malla", x.idMalla},
        {"id_asignatura", x.idAsignatura},
        {"nombre", x.nombre},
        {"numero_semestre", x.numeroSemestre},
        {"tipo_ramo", x.tipoRamo},
        {"creditos", x.creditos}
    };
}


// ==================================================
// SERIALIZACION DE PRERREQUISITOS
// ==================================================

json::object serializar(
    const PrerrequisitoMalla& x
) {
    return {
        {"id_ramo", x.idRamo},
        {"nombre_ramo", x.nombreRamo},
        {"id_ramo_requerido", x.idRamoRequerido},
        {"nombre_ramo_requerido", x.nombreRamoRequerido}
    };
}


// ==================================================
// SERIALIZACION DE TRAYECTORIAS
// ==================================================

json::object serializar(
    const EstudianteMalla& x
) {
    return {
        {"id_estudiante_malla", x.idEstudianteMalla},
        {"rut_estudiante", x.rutEstudiante},
        {"id_malla", x.idMalla},
        {"nombre_malla", x.nombreMalla},
        {"id_carrera", x.idCarrera},
        {"nombre_carrera", x.nombreCarrera},
        {"fecha_ingreso", x.fechaIngreso},
        {"fecha_termino", opcional(x.fechaTermino)},
        {"estado", x.estado}
    };
}


// ==================================================
// SERIALIZACION DE ESTUDIANTES
// ==================================================

json::object serializar(
    const Estudiante& estudiante
) {
    const auto d = estudiante.obtenerDatos();

    return {

        // Informacion personal.

        {"rut", d.rut},
        {"nombres", d.nombres},
        {"apellido_paterno", d.apellidoPaterno},
        {"apellido_materno", opcional(d.apellidoMaterno)},
        {"fecha_nacimiento", d.fechaNacimiento},
        {"genero", opcional(d.genero)},
        {"correo_institucional", d.correoInstitucional},
        {"telefono", opcional(d.telefono)},
        {"estado", estudiante.obtenerEstado()},

        // Informacion academica.

        {"id_carrera", opcional(d.idCarrera)},
        {"nombre_carrera", opcional(d.nombreCarrera)}
    };
}


// ==================================================
// SERIALIZACION DEL HISTORIAL
// ==================================================

json::object serializar(
    const HistorialEstado& x
) {
    return {
        {"rut_estudiante", x.rutEstudiante},
        {"estado_anterior", x.estadoAnterior},
        {"estado_nuevo", x.estadoNuevo},
        {"motivo", x.motivo},
        {"usuario_responsable", x.usuarioResponsable},
        {
            "fecha_cambio",
            static_cast<std::int64_t>(x.fechaCambio)
        }
    };
}


// ==================================================
// SERIALIZACION DE LISTAS
// ==================================================

template <typename T>
json::array serializarLista(
    const std::vector<T>& lista
) {
    json::array resultado;

    for (const auto& elemento : lista) {
        resultado.push_back(
            serializar(elemento)
        );
    }

    return resultado;
}


// ==================================================
// SERIALIZACION DE FICHA ACADEMICA
// ==================================================

json::object serializar(
    const FichaAcademica& x
) {
    return {
        {"rut", x.rut},
        {"nombres", x.nombres},
        {"apellido_paterno", x.apellidoPaterno},
        {"apellido_materno", opcional(x.apellidoMaterno)},
        {"correo_institucional", x.correo},
        {"estado", x.estado},

        {
            "id_estudiante_malla",
            opcional(x.idEstudianteMalla)
        },

        {"id_carrera", opcional(x.idCarrera)},
        {"nombre_carrera", opcional(x.nombreCarrera)},
        {"id_facultad", opcional(x.idFacultad)},
        {"nombre_facultad", opcional(x.nombreFacultad)},
        {"id_malla", opcional(x.idMalla)},
        {"nombre_malla", opcional(x.nombreMalla)},
        {"fecha_ingreso", opcional(x.fechaIngreso)},
        {"estado_trayectoria", opcional(x.estadoTrayectoria)},

        {"ramos_malla", serializarLista(x.ramosMalla)}
    };
}


// ==================================================
// CONSTRUCCION DE MODELOS
// ==================================================

DatosEstudiante extraerEstudiante(
    const json::object& o
) {
    DatosEstudiante d;

    d.rut = texto(o, "rut");

    d.nombres = texto(o, "nombres");

    d.apellidoPaterno =
        texto(o, "apellido_paterno");

    d.apellidoMaterno =
        textoOpcional(o, "apellido_materno");

    d.fechaNacimiento =
        texto(o, "fecha_nacimiento");

    d.genero =
        textoOpcional(o, "genero");

    d.correoInstitucional =
        texto(o, "correo_institucional");

    d.telefono =
        textoOpcional(o, "telefono");

    d.estado = true;

    return d;
}


// ==================================================
// FACULTADES
// ==================================================

Respuesta manejarFacultades(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& p
) {
    GestorCatalogos gestor;

    const auto metodo = req.method();

    if (metodo == http::verb::get && p.size() == 2) {

        exigirPermiso(usuario, "facultades:ver");

        return responder(
            http::status::ok,
            serializarLista(gestor.facultades())
        );
    }

    exigirPermiso(usuario, "facultades:gestionar");
    exigirAdministrador(usuario);

    if (metodo == http::verb::post && p.size() == 2) {

        const auto o = cuerpo(req);

        FacultadAcademica f;

        f.nombre = texto(o, "nombre");

        return resultadoOperacion(
            gestor.crearFacultad(f),
            "Facultad registrada",
            http::status::created
        );
    }

    if (metodo == http::verb::put && p.size() == 3) {

        const auto o = cuerpo(req);

        FacultadAcademica f;

        f.id = p[2];
        f.nombre = texto(o, "nombre");

        return resultadoOperacion(
            gestor.editarFacultad(f),
            "Facultad actualizada"
        );
    }

    if (
        metodo == http::verb::patch &&
        p.size() == 4 &&
        p[3] == "estado"
    ) {
        const auto o = cuerpo(req);

        return resultadoOperacion(
            gestor.cambiarEstadoFacultad(
                p[2],
                booleano(o, "estado")
            ),
            "Estado de facultad actualizado"
        );
    }

    return error(
        http::status::not_found,
        "Ruta de facultades no encontrada."
    );
}


// ==================================================
// CARRERAS
// ==================================================

Respuesta manejarCarreras(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& p
) {
    GestorCatalogos gestor;

    const auto metodo = req.method();

    if (metodo == http::verb::get && p.size() == 2) {

        exigirPermiso(usuario, "carreras:ver");

        return responder(
            http::status::ok,
            serializarLista(
                limitarLista(
                    usuario,
                    gestor.carreras(),
                    &CarreraAcademica::id
                )
            )
        );
    }

    exigirPermiso(usuario, "carreras:gestionar");
    exigirAdministrador(usuario);

    if (metodo == http::verb::post && p.size() == 2) {

        const auto o = cuerpo(req);

        CarreraAcademica c;

        c.nombre = texto(o, "nombre");
        c.idFacultad = texto(o, "id_facultad");

        // Una carrera nueva no esta a cargo de ningun jefe.
        if (AlcanceCarrera(usuario).limitado()) {
            throw AccesoDenegado(
                "Solo puedes gestionar tu propia carrera."
            );
        }

        return resultadoOperacion(
            gestor.crearCarrera(c),
            "Carrera registrada",
            http::status::created
        );
    }

    if (metodo == http::verb::put && p.size() == 3) {

        const auto o = cuerpo(req);

        CarreraAcademica c;

        c.id = p[2];
        c.nombre = texto(o, "nombre");
        c.idFacultad = texto(o, "id_facultad");

        AlcanceCarrera(usuario).exigirCarrera(c.id);

        return resultadoOperacion(
            gestor.editarCarrera(c),
            "Carrera actualizada"
        );
    }

    if (
        metodo == http::verb::patch &&
        p.size() == 4 &&
        p[3] == "estado"
    ) {
        const auto o = cuerpo(req);

        AlcanceCarrera(usuario).exigirCarrera(p[2]);

        return resultadoOperacion(
            gestor.cambiarEstadoCarrera(
                p[2],
                booleano(o, "estado")
            ),
            "Estado de carrera actualizado"
        );
    }

    return error(
        http::status::not_found,
        "Ruta de carreras no encontrada."
    );
}


// ==================================================
// ASIGNATURAS
// ==================================================

Respuesta manejarAsignaturas(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& p
) {
    GestorAcademico gestor;
    GestorCatalogos catalogos;

    const auto metodo = req.method();

    if (metodo == http::verb::get) {

        exigirPermiso(usuario, "ramos:ver");

        if (p.size() == 2) {

            return responder(
                http::status::ok,
                serializarLista(gestor.asignaturas())
            );
        }

        if (p.size() == 3) {

            const auto a =
                gestor.obtenerAsignatura(p[2]);

            if (!a) {
                throw NoEncontrado(
                    "Asignatura no encontrada."
                );
            }

            return responder(
                http::status::ok,
                serializar(*a)
            );
        }
    }

    exigirPermiso(usuario, "ramos:gestionar");
    exigirAdministrador(usuario);

    if (metodo == http::verb::post && p.size() == 2) {

        const auto o = cuerpo(req);

        Asignatura a;

        a.idAsignatura = texto(o, "id_asignatura");
        a.nombre = texto(o, "nombre");
        a.creditos = numero(o, "creditos");

        return resultadoOperacion(
            gestor.crearAsignatura(a),
            "Asignatura registrada",
            http::status::created
        );
    }

    if (metodo == http::verb::put && p.size() == 3) {

        const auto o = cuerpo(req);

        Asignatura a;

        a.idAsignatura = p[2];
        a.nombre = texto(o, "nombre");
        a.creditos = numero(o, "creditos");

        return resultadoOperacion(
            gestor.editarAsignatura(a),
            "Asignatura actualizada"
        );
    }

    if (
        metodo == http::verb::patch &&
        p.size() == 4 &&
        p[3] == "creditos"
    ) {
        const auto o = cuerpo(req);

        return resultadoOperacion(
            catalogos.definirCreditos(
                p[2],
                numero(o, "creditos")
            ),
            "Creditos actualizados"
        );
    }

    return error(
        http::status::not_found,
        "Ruta de asignaturas no encontrada."
    );
}


// ==================================================
// MALLAS CURRICULARES
// ==================================================

Respuesta manejarMallas(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& p
) {
    GestorAcademico gestor;
    GestorCatalogos catalogos;

    const auto metodo = req.method();

    if (metodo == http::verb::get) {

        exigirPermiso(usuario, "mallas:ver");

        if (p.size() == 2) {

            const auto q = consulta(
                std::string(req.target())
            );

            return responder(
                http::status::ok,
                serializarLista(
                    limitarLista(
                        usuario,
                        gestor.mallas(
                            parametro(q, "carrera")
                        ),
                        &MallaCurricular::idCarrera
                    )
                )
            );
        }

        AlcanceCarrera(usuario).exigirMalla(p[2]);

        if (p.size() == 3) {

            const auto m = gestor.obtenerMalla(p[2]);

            if (!m) {
                throw NoEncontrado(
                    "Malla curricular no encontrada."
                );
            }

            return responder(
                http::status::ok,
                serializar(*m)
            );
        }

        if (
            p.size() == 4 &&
            (
                p[3] == "ramos" ||
                p[3] == "asignaturas" ||
                p[3] == "malla" ||
                p[3] == "prerrequisitos"
            )
        ) {
            exigirPermiso(usuario, "ramos:ver");

            if (!gestor.obtenerMalla(p[2])) {
                throw NoEncontrado(
                    "Malla curricular no encontrada."
                );
            }

            if (p[3] == "prerrequisitos") {

                return responder(
                    http::status::ok,
                    serializarLista(
                        catalogos.prerrequisitos(p[2])
                    )
                );
            }

            return responder(
                http::status::ok,
                serializarLista(
                    catalogos.ramosMalla(p[2])
                )
            );
        }
    }

    exigirPermiso(usuario, "mallas:gestionar");
    exigirAdministrador(usuario);

    const AlcanceCarrera alcance(usuario);

    // Cubre la malla, sus ramos y sus prerrequisitos.
    if (p.size() >= 3) {
        alcance.exigirMalla(p[2]);
    }


    if (metodo == http::verb::post && p.size() == 2) {

        const auto o = cuerpo(req);

        MallaCurricular m;

        m.idCarrera = texto(o, "id_carrera");
        m.nombre = texto(o, "nombre");
        m.anioVigencia = numero(o, "anio_vigencia");

        m.cantidadSemestres =
            numero(o, "cantidad_semestres");

        alcance.exigirCarrera(m.idCarrera);

        return resultadoOperacion(
            gestor.crearMalla(m),
            "Malla curricular registrada",
            http::status::created
        );
    }

    if (metodo == http::verb::put && p.size() == 3) {

        const auto o = cuerpo(req);

        return resultadoOperacion(
            catalogos.actualizarMalla(
                p[2],
                texto(o, "nombre"),
                numero(o, "anio_vigencia"),
                numero(o, "cantidad_semestres"),
                booleano(o, "estado")
            ),
            "Malla curricular actualizada"
        );
    }

    if (
        p.size() >= 4 &&
        (
            p[3] == "ramos" ||
            p[3] == "asignaturas"
        )
    ) {
        exigirPermiso(usuario, "ramos:gestionar");

        if (
            metodo == http::verb::post &&
            p.size() == 4
        ) {
            const auto o = cuerpo(req);

            return resultadoOperacion(
                catalogos.asociarAsignatura(
                    p[2],
                    texto(o, "id_asignatura"),
                    numero(o, "numero_semestre"),
                    texto(o, "tipo_ramo")
                ),
                "Ramo asociado a la malla",
                http::status::created
            );
        }

        if (
            metodo == http::verb::put &&
            p.size() == 5
        ) {
            const auto o = cuerpo(req);

            return resultadoOperacion(
                catalogos.editarRamoMalla(
                    p[2],
                    p[4],
                    numero(o, "numero_semestre"),
                    texto(o, "tipo_ramo")
                ),
                "Ramo actualizado"
            );
        }

        if (
            metodo == http::verb::delete_ &&
            p.size() == 5
        ) {
            return resultadoOperacion(
                catalogos.quitarAsignatura(
                    p[2],
                    p[4]
                ),
                "Ramo desasociado"
            );
        }
    }

    if (
        p.size() >= 4 &&
        p[3] == "prerrequisitos"
    ) {
        exigirPermiso(usuario, "ramos:gestionar");

        if (
            metodo == http::verb::post &&
            p.size() == 4
        ) {
            const auto o = cuerpo(req);

            return resultadoOperacion(
                catalogos.crearPrerrequisito(
                    p[2],
                    texto(o, "id_ramo"),
                    texto(o, "id_ramo_requerido")
                ),
                "Prerrequisito registrado",
                http::status::created
            );
        }

        if (
            metodo == http::verb::delete_ &&
            p.size() == 6
        ) {
            return resultadoOperacion(
                catalogos.eliminarPrerrequisito(
                    p[2],
                    p[4],
                    p[5]
                ),
                "Prerrequisito eliminado"
            );
        }
    }

    return error(
        http::status::not_found,
        "Ruta de mallas no encontrada."
    );
}


// ==================================================
// ESTUDIANTES
// ==================================================

Respuesta manejarEstudiantes(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& p
) {
    GestorEstudiantes gestor;
    GestorAcademico academico;
    GestorCatalogos catalogos;

    const auto metodo = req.method();


    // ==================================================
    // BUSCAR Y REGISTRAR ESTUDIANTES
    // ==================================================

    if (p.size() == 2) {

        if (metodo == http::verb::get) {

            exigirPermiso(usuario, "estudiantes:ver");
            exigirAdministrador(usuario);

            const auto q = consulta(
                std::string(req.target())
            );

            FiltrosEstudiante filtros;

            filtros.rut =
                parametro(q, "rut");

            filtros.nombres =
                parametro(q, "nombre");

            filtros.apellidoPaterno =
                parametro(q, "apellido_paterno");

            filtros.apellidoMaterno =
                parametro(q, "apellido_materno");

            filtros.estado =
                parametro(q, "estado");

            filtros.carrera =
                parametro(q, "carrera");

            // Limitar al jefe a los estudiantes de su carrera
            // y a quienes aun no tienen una malla asignada.
            filtros.alcanceCarreras =
                AlcanceCarrera(usuario).parametroCarreras();

            const auto pagina = obtenerPagina(
                parametro(q, "pagina")
            );

            return responder(
                http::status::ok,
                serializarLista(
                    gestor.buscarEstudiantes(
                        filtros,
                        pagina
                    )
                )
            );
        }

        if (metodo == http::verb::post) {

            exigirPermiso(usuario, "estudiantes:crear");
            exigirAdministrador(usuario);

            const auto d = extraerEstudiante(
                cuerpo(req)
            );

            return resultadoOperacion(
                gestor.registrarEstudiante(d),
                "Estudiante registrado",
                http::status::created
            );
        }
    }


    // ==================================================
    // OPERACIONES SOBRE UN ESTUDIANTE
    // ==================================================

    if (p.size() >= 3) {

        const auto rut =
            ValidadorRut::normalizar(p[2]);

        if (!ValidadorRut::validar(rut)) {
            throw std::invalid_argument(
                "RUT invalido."
            );
        }


        // Obtener estudiante por RUT.

        if (
            metodo == http::verb::get &&
            p.size() == 3
        ) {
            exigirPermiso(usuario, "estudiantes:ver");
            exigirAdministrador(usuario);

            AlcanceCarrera(usuario)
                .exigirEstudianteOSinMalla(rut);

            const auto estudiante =
                gestor.obtenerEstudiante(rut);

            if (!estudiante) {
                throw NoEncontrado(
                    "Estudiante no encontrado."
                );
            }

            return responder(
                http::status::ok,
                serializar(*estudiante)
            );
        }


        // Actualizar datos personales.

        if (
            metodo == http::verb::put &&
            p.size() == 3
        ) {
            exigirPermiso(usuario, "estudiantes:editar");
            exigirAdministrador(usuario);

            AlcanceCarrera(usuario).exigirEstudiante(rut);

            const auto d = extraerEstudiante(
                cuerpo(req)
            );

            return resultadoOperacion(
                gestor.editarEstudiante(rut, d),
                "Estudiante actualizado"
            );
        }


        // Consultar ficha academica.

        if (
            p.size() == 4 &&
            p[3] == "ficha"
        ) {
            if (metodo == http::verb::get) {

                exigirAccesoEstudiante(
                    usuario,
                    rut,
                    "trayectoria:ver"
                );

                const auto ficha =
                    catalogos.ficha(rut);

                if (!ficha) {
                    throw NoEncontrado(
                        "Ficha academica no encontrada."
                    );
                }

                return responder(
                    http::status::ok,
                    serializar(*ficha)
                );
            }
        }


        // Consultar historial de estados.

        if (
            p.size() == 4 &&
            p[3] == "historial"
        ) {
            if (metodo == http::verb::get) {

                exigirPermiso(usuario, "estudiantes:ver");
                exigirAdministrador(usuario);

                AlcanceCarrera(usuario)
                    .exigirEstudianteOSinMalla(rut);

                return responder(
                    http::status::ok,
                    serializarLista(
                        gestor.consultarHistorial(rut)
                    )
                );
            }
        }


        // Cambiar estado del estudiante.

        if (
            p.size() == 4 &&
            p[3] == "estado"
        ) {
            if (metodo == http::verb::post) {

                exigirPermiso(usuario, "estudiantes:editar");
                exigirAdministrador(usuario);

                AlcanceCarrera(usuario).exigirEstudiante(rut);

                const auto o = cuerpo(req);

                return resultadoOperacion(
                    gestor.cambiarEstado(
                        rut,
                        booleano(o, "estado"),
                        texto(o, "motivo"),
                        usuario.idUsuario()
                    ),
                    "Estado del estudiante actualizado"
                );
            }
        }


        // Consultar o asignar trayectoria academica.

        if (
            p.size() == 4 &&
            (
                p[3] == "trayectoria" ||
                p[3] == "plan"
            )
        ) {
            if (metodo == http::verb::get) {

                exigirAccesoEstudiante(
                    usuario,
                    rut,
                    "trayectoria:ver"
                );

                const auto trayectoria =
                    academico.trayectoriaActual(rut);

                if (!trayectoria) {
                    throw NoEncontrado(
                        "Estudiante sin trayectoria abierta."
                    );
                }

                return responder(
                    http::status::ok,
                    serializar(*trayectoria)
                );
            }

            if (
                metodo == http::verb::post ||
                metodo == http::verb::put
            ) {
                exigirPermiso(
                    usuario,
                    "trayectoria:gestionar"
                );

                exigirAdministrador(usuario);

                const auto o = cuerpo(req);

                const AlcanceCarrera alcance(usuario);

                alcance.exigirEstudianteOSinMalla(rut);
                alcance.exigirMalla(texto(o, "id_malla"));

                return resultadoOperacion(
                    academico.asignarMalla(
                        rut,
                        texto(o, "id_malla"),
                        texto(o, "fecha_ingreso")
                    ),
                    "Trayectoria academica registrada",
                    http::status::created
                );
            }
        }


        // Consultar historial de trayectorias.

        if (
            metodo == http::verb::get &&
            p.size() == 5 &&
            p[3] == "trayectoria" &&
            p[4] == "historial"
        ) {
            exigirAccesoEstudiante(
                usuario,
                rut,
                "trayectoria:ver"
            );

            return responder(
                http::status::ok,
                serializarLista(
                    academico.historialTrayectoria(rut)
                )
            );
        }
    }

    return error(
        http::status::not_found,
        "Ruta de estudiantes no encontrada."
    );
}


// ==================================================
// TRAYECTORIAS
// ==================================================

Respuesta manejarTrayectorias(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& p
) {
    exigirPermiso(usuario, "trayectoria:gestionar");
    exigirAdministrador(usuario);

    GestorAcademico gestor;

    if (
        req.method() == http::verb::patch &&
        p.size() == 4 &&
        p[3] == "estado"
    ) {
        const auto o = cuerpo(req);

        AlcanceCarrera(usuario).exigirTrayectoria(p[2]);

        return resultadoOperacion(
            gestor.cambiarEstadoTrayectoria(
                p[2],
                texto(o, "estado"),
                textoOpcional(o, "fecha_termino")
            ),
            "Estado de trayectoria actualizado"
        );
    }

    return error(
        http::status::not_found,
        "Ruta de trayectoria no encontrada."
    );
}


// ==================================================
// DISTRIBUCION DE SOLICITUDES
// ==================================================

Respuesta distribuir(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& p
) {
    if (p.size() < 2 || p[0] != "api") {

        return error(
            http::status::not_found,
            "Ruta no encontrada."
        );
    }

    if (p[1] == "facultades") {
        return manejarFacultades(req, usuario, p);
    }

    if (p[1] == "carreras") {
        return manejarCarreras(req, usuario, p);
    }

    if (p[1] == "asignaturas") {
        return manejarAsignaturas(req, usuario, p);
    }

    if (
        p[1] == "mallas" ||
        p[1] == "planes"
    ) {
        return manejarMallas(req, usuario, p);
    }

    if (p[1] == "estudiantes") {
        return manejarEstudiantes(req, usuario, p);
    }

    if (p[1] == "trayectorias") {
        return manejarTrayectorias(req, usuario, p);
    }

    return error(
        http::status::not_found,
        "Ruta academica no encontrada."
    );
}


} // namespace


// ==================================================
// RECONOCIMIENTO DE RUTAS
// ==================================================

bool ControladorEstudiantesAcademico::puedeManejar(
    const std::string& ruta
) const {
    const auto p = ruta.substr(
        0,
        ruta.find('?')
    );

    const std::vector<std::string> rutas = {

        "/api/estado",
        "/api/estudiantes",
        "/api/facultades",
        "/api/carreras",
        "/api/asignaturas",
        "/api/mallas",
        "/api/planes",
        "/api/trayectorias",
        "/api/malla",
        "/api/prerrequisitos",
        "/api/creditos",
        "/api/ficha"
    };

    for (const auto& base : rutas) {

        if (
            p == base ||
            p.rfind(base + "/", 0) == 0
        ) {
            return true;
        }
    }

    return false;
}


// ==================================================
// CONTROLADOR PRINCIPAL
// ==================================================

http::response<http::string_body>
ControladorEstudiantesAcademico::manejar(
    const http::request<http::string_body>& req
) {
    auto ejecutar = [&]() -> Respuesta {

        try {

            const std::string destino(req.target());

            const auto ruta = destino.substr(
                0,
                destino.find('?')
            );


            // ==================================================
            // ENDPOINT DE DISPONIBILIDAD
            // ==================================================

            if (
                ruta == "/api/estado" &&
                req.method() == http::verb::get
            ) {
                ConexionPostgreSQL db;

                db.ejecutar("SELECT 1");

                return responder(
                    http::status::ok,
                    json::object{
                        {"conexion", "correcta"},
                        {"base_de_datos", "disponible"}
                    }
                );
            }


            // ==================================================
            // AUTENTICACION
            // ==================================================

            PeticionBeast peticion(req);

            Usuario usuario =
                peticion.usuarioActual();

            usuario.asegurarActivo();

            if (usuario.debeCambiarContrasena()) {

                throw AccesoDenegado(
                    "Debes cambiar tu contrasena provisional."
                );
            }


            // ==================================================
            // AUTORIZACION Y EJECUCION
            // ==================================================

            return distribuir(
                req,
                usuario,
                segmentos(ruta)
            );


        // ==================================================
        // MANEJO DE ERRORES DE NEGOCIO
        // ==================================================

        } catch (const ErrorDeNegocio& e) {

            return error(
                static_cast<http::status>(
                    e.codigoHttp()
                ),
                e.mensaje()
            );


        // ==================================================
        // MANEJO DE ERRORES DE POSTGRESQL
        // ==================================================

        } catch (const ErrorBaseDatos& e) {

            std::cerr
                << "Error PostgreSQL. SQLSTATE: "
                << e.codigoSQL
                << '\n';

            if (e.codigoSQL.rfind("08", 0) == 0) {

                return error(
                    http::status::service_unavailable,
                    "Base de datos no disponible."
                );
            }

            if (e.codigoSQL == "23505") {

                return error(
                    http::status::conflict,
                    "El registro ya existe."
                );
            }

            if (
                e.codigoSQL.rfind("23", 0) == 0 ||
                e.codigoSQL.rfind("22", 0) == 0 ||
                e.codigoSQL == "P0001"
            ) {
                return error(
                    http::status::bad_request,
                    "La operacion incumple una restriccion "
                    "de la base de datos."
                );
            }

            return error(
                http::status::internal_server_error,
                "Error interno de base de datos."
            );


        // ==================================================
        // MANEJO DE ARGUMENTOS INVALIDOS
        // ==================================================

        } catch (const std::invalid_argument& e) {

            return error(
                http::status::bad_request,
                e.what()
            );


        // ==================================================
        // MANEJO DE ERRORES INTERNOS
        // ==================================================

        } catch (const std::exception&) {

            std::cerr
                << "Error interno del controlador academico."
                << '\n';

            return error(
                http::status::internal_server_error,
                "Error interno del servidor."
            );
        }
    };

    auto respuesta = ejecutar();

    respuesta.version(req.version());

    aplicarCors(respuesta);

    return respuesta;
}