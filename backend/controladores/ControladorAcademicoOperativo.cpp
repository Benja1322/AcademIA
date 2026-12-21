#include "ControladorAcademicoOperativo.hpp"

#include "http/PeticionBeast.hpp"
#include "dominio/Excepciones.h"

#include "../academico/GestorOperativo.hpp"
#include "../academico/GestorEvaluaciones.hpp"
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
#include <utility>
#include <limits>
#include <cstdint>

namespace http = boost::beast::http;
namespace json = boost::json;

namespace {

using Respuesta = http::response<http::string_body>;
using Solicitud = http::request<http::string_body>;


// ==================================================
// RESPUESTAS HTTP
// ==================================================

Respuesta responder(
    http::status estado,
    const json::value& contenido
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

    res.body() = json::serialize(contenido);

    res.prepare_payload();

    return res;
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
    bool realizado,
    const std::string& mensaje,
    http::status estado = http::status::ok
) {
    if (!realizado) {

        return error(
            http::status::conflict,
            "No fue posible realizar la operacion. "
            "Verifica los datos y el estado academico."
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
            "No tienes permiso para esta operacion."
        );
    }
}


bool esPersonal(const Usuario& usuario) {
    return usuario.esAdministrador() ||
        usuario.tieneRol("Docente") ||
        usuario.tieneRol("Jefe de Carrera");
}


// Operaciones de gestion: personal academico con el permiso requerido.
void exigirAdministrador(
    const Usuario& usuario,
    const std::string& permiso
) {
    exigirPermiso(usuario, permiso);

    if (!esPersonal(usuario)) {

        throw AccesoDenegado(
            "Operacion restringida al personal academico."
        );
    }
}


std::string rutEstudianteActual(
    const Usuario& usuario
) {
    if (
        !usuario.tieneRol("Estudiante") ||
        !usuario.titular()
    ) {
        throw AccesoDenegado(
            "Acceso academico no autorizado."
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


void exigirTitular(
    const Usuario& usuario,
    const std::string& rut
) {
    if (esPersonal(usuario)) {
        return;
    }

    if (
        rutEstudianteActual(usuario) !=
        ValidadorRut::normalizar(rut)
    ) {

        throw AccesoDenegado(
            "No puedes consultar datos de otro estudiante."
        );
    }
}


std::string limitarEstudiante(
    const Usuario& usuario,
    const std::string& filtro
) {
    if (esPersonal(usuario)) {
        return filtro;
    }

    const std::string rut =
        rutEstudianteActual(usuario);

    if (
        !filtro.empty() &&
        ValidadorRut::normalizar(filtro) != rut
    ) {

        throw AccesoDenegado(
            "No puedes consultar datos de otro estudiante."
        );
    }

    return rut;
}


void exigirAccesoCurso(
    const Usuario& usuario,
    const std::string& idCurso,
    bool soloLectura = false
) {

    if (usuario.esAdministrador()) {
        return;
    }

    // Un jefe solo accede a los cursos de su carrera.
    if (usuario.tieneRol("Jefe de Carrera")) {

        const AlcanceCarrera alcance(usuario);

        if (soloLectura) {
            alcance.exigirLecturaCurso(idCurso);
        } else {
            alcance.exigirCurso(idCurso);
        }

        return;
    }

    // Un docente solo accede a los cursos que dicta.
    if (usuario.tieneRol("Docente")) {

        GestorOperativo gestorCursos;

        const auto curso =
            gestorCursos.obtenerCurso(idCurso);

        if (
            !curso ||
            !usuario.titular() ||
            ValidadorRut::normalizar(curso->rutFuncionario) !=
            ValidadorRut::normalizar(usuario.titular()->rut())
        ) {
            throw AccesoDenegado(
                "Solo puedes gestionar los cursos que dictas."
            );
        }

        return;
    }

    const std::string rut =
        rutEstudianteActual(usuario);

    GestorOperativo gestor;

    const auto inscripciones =
        gestor.inscripciones(
            idCurso,
            rut
        );

    if (inscripciones.empty()) {

        throw AccesoDenegado(
            "No tienes una inscripcion en este curso."
        );
    }
}


// Verifica el acceso al curso al que pertenece una evaluacion.
void exigirAccesoEvaluacion(
    const Usuario& usuario,
    const std::string& idEvaluacion
) {

    if (usuario.esAdministrador()) {
        return;
    }

    if (usuario.tieneRol("Jefe de Carrera")) {

        AlcanceCarrera(usuario).exigirEvaluacion(idEvaluacion);

        return;
    }

    GestorEvaluaciones gestorEvaluaciones;

    const auto evaluacion =
        gestorEvaluaciones.obtenerEvaluacion(idEvaluacion);

    if (!evaluacion.has_value()) {
        throw AccesoDenegado(
            "La evaluacion indicada no existe o no es accesible."
        );
    }

    exigirAccesoCurso(usuario, evaluacion->idCurso);
}


// Limita las listas a la carrera del jefe. Para los demas
// roles devuelve la lista sin cambios. Con id_carrera, el
// jefe y el Administrador ven solamente esa carrera.


template <typename T, typename Campo, typename Visibles>
std::vector<T> limitarLista(
    const Usuario& usuario,
    const std::map<std::string, std::string>& consulta,
    std::vector<T> lista,
    Campo campo,
    Visibles visibles
) {

    AlcanceCarrera alcance(usuario);

    const auto idCarrera = consulta.find("id_carrera");

    if (idCarrera != consulta.end()) {
        alcance.restringir(idCarrera->second);
    }

    if (!alcance.limitado()) {
        return lista;
    }

    return filtrarPorAlcance(
        std::move(lista),
        (alcance.*visibles)(),
        campo
    );
}


// ==================================================
// PROCESAMIENTO DE RUTAS
// ==================================================

std::string extraerRutaSinQuery(
    const std::string& destino
) {
    return destino.substr(
        0,
        destino.find('?')
    );
}


bool empiezaConRuta(
    const std::string& ruta,
    const std::string& prefijo
) {
    return ruta == prefijo ||
           ruta.rfind(prefijo + "/", 0) == 0;
}


int hexadecimal(char caracter) {

    if (caracter >= '0' && caracter <= '9') {
        return caracter - '0';
    }

    if (caracter >= 'a' && caracter <= 'f') {
        return caracter - 'a' + 10;
    }

    if (caracter >= 'A' && caracter <= 'F') {
        return caracter - 'A' + 10;
    }

    return -1;
}


std::string decodificarUrl(
    const std::string& valor,
    bool consulta = false
) {
    std::string resultado;

    for (
        std::size_t i = 0;
        i < valor.size();
        ++i
    ) {

        char caracter = valor[i];

        if (caracter == '%') {

            if (i + 2 >= valor.size()) {

                throw std::invalid_argument(
                    "URL no valida."
                );
            }

            const int alto =
                hexadecimal(valor[i + 1]);

            const int bajo =
                hexadecimal(valor[i + 2]);

            if (alto < 0 || bajo < 0) {

                throw std::invalid_argument(
                    "URL no valida."
                );
            }

            caracter = static_cast<char>(
                alto * 16 + bajo
            );

            i += 2;

        } else if (
            consulta &&
            caracter == '+'
        ) {

            caracter = ' ';
        }

        const unsigned char codigo =
            static_cast<unsigned char>(caracter);

        if (
            codigo < 32 ||
            codigo == 127 ||
            (
                !consulta &&
                (
                    caracter == '/' ||
                    caracter == '\\'
                )
            )
        ) {

            throw std::invalid_argument(
                "Caracter no permitido en URL."
            );
        }

        resultado += caracter;
    }

    return resultado;
}


std::vector<std::string> segmentos(
    const std::string& ruta
) {
    std::vector<std::string> partes;

    if (
        ruta.empty() ||
        ruta.front() != '/'
    ) {

        throw std::invalid_argument(
            "Ruta no valida."
        );
    }

    std::stringstream flujo(
        ruta.substr(1)
    );

    std::string parte;

    while (
        std::getline(flujo, parte, '/')
    ) {

        if (parte.empty()) {

            throw std::invalid_argument(
                "Ruta no valida."
            );
        }

        partes.push_back(
            decodificarUrl(parte)
        );
    }

    return partes;
}


std::map<std::string, std::string>
parametrosConsulta(
    const std::string& destino
) {
    std::map<std::string, std::string> datos;

    const auto posicion =
        destino.find('?');

    if (posicion == std::string::npos) {
        return datos;
    }

    std::stringstream flujo(
        destino.substr(posicion + 1)
    );

    std::string parametro;

    while (
        std::getline(flujo, parametro, '&')
    ) {

        if (parametro.empty()) {
            continue;
        }

        const auto igual =
            parametro.find('=');

        const std::string clave =
            decodificarUrl(
                parametro.substr(0, igual),
                true
            );

        const std::string valor =
            igual == std::string::npos
                ? ""
                : decodificarUrl(
                    parametro.substr(igual + 1),
                    true
                );

        if (
            clave.empty() ||
            datos.count(clave) != 0
        ) {

            throw std::invalid_argument(
                "Parametro de consulta no valido."
            );
        }

        datos.emplace(clave, valor);
    }

    return datos;
}


std::string parametro(
    const std::map<
        std::string,
        std::string
    >& datos,
    const std::string& nombre
) {
    const auto encontrado =
        datos.find(nombre);

    return encontrado == datos.end()
        ? ""
        : encontrado->second;
}


// ==================================================
// LECTURA DE JSON
// ==================================================

json::object leerCuerpo(
    const Solicitud& req
) {
    boost::system::error_code codigo;

    const auto contenido =
        json::parse(req.body(), codigo);

    if (
        codigo ||
        !contenido.is_object()
    ) {

        throw std::invalid_argument(
            "El cuerpo debe ser un objeto JSON valido."
        );
    }

    return contenido.as_object();
}


std::string texto(
    const json::object& datos,
    const std::string& campo
) {
    const auto* valor =
        datos.if_contains(campo);

    if (
        !valor ||
        !valor->is_string()
    ) {

        throw std::invalid_argument(
            "Campo de texto requerido: " + campo
        );
    }

    const auto& cadena =
        valor->as_string();

    std::string resultado(
        cadena.data(),
        cadena.size()
    );

    if (
        resultado.empty() ||
        resultado.find('\0') != std::string::npos
    ) {

        throw std::invalid_argument(
            "Campo no valido: " + campo
        );
    }

    return resultado;
}


int entero(
    const json::object& datos,
    const std::string& campo
) {
    const auto* valor =
        datos.if_contains(campo);

    if (!valor || !valor->is_int64()) {

        throw std::invalid_argument(
            "Campo entero requerido: " + campo
        );
    }

    const auto numero =
        valor->as_int64();

    if (
        numero < std::numeric_limits<int>::min() ||
        numero > std::numeric_limits<int>::max()
    ) {

        throw std::invalid_argument(
            "Campo fuera de rango: " + campo
        );
    }

    return static_cast<int>(numero);
}


std::optional<int> enteroOpcional(
    const json::object& datos,
    const std::string& campo
) {
    const auto* valor =
        datos.if_contains(campo);

    if (!valor || valor->is_null()) {
        return std::nullopt;
    }

    return entero(datos, campo);
}


std::optional<std::string> textoOpcional(
    const json::object& datos,
    const std::string& campo
) {
    const auto* valor =
        datos.if_contains(campo);

    if (!valor || valor->is_null()) {
        return std::nullopt;
    }

    return texto(datos, campo);
}


bool booleano(
    const json::object& datos,
    const std::string& campo
) {
    const auto* valor =
        datos.if_contains(campo);

    if (!valor || !valor->is_bool()) {

        throw std::invalid_argument(
            "Campo booleano requerido: " + campo
        );
    }

    return valor->as_bool();
}


// ==================================================
// SERIALIZACION JSON
// ==================================================

json::value opcional(
    const std::optional<std::string>& valor
) {
    return valor.has_value()
        ? json::value(valor.value())
        : json::value(nullptr);
}


json::value opcional(
    const std::optional<int>& valor
) {
    return valor.has_value()
        ? json::value(valor.value())
        : json::value(nullptr);
}


json::object serializar(
    const PeriodoAcademico& p
) {
    return {

        {"id_periodo", p.idPeriodo},
        {"fecha_inicio", p.fechaInicio},
        {"semestre", p.semestre}

    };
}


json::object serializar(
    const CursoAcademico& c
) {
    return {

        {"id_curso", c.idCurso},
        {"paralelo", c.paralelo},
        {"estado", c.estado},

        {"id_asignatura", c.idAsignatura},
        {"nombre_asignatura", c.nombreAsignatura},

        {"id_periodo", c.idPeriodo},
        {"fecha_inicio_periodo", c.fechaInicioPeriodo},
        {"semestre_periodo", c.semestrePeriodo},

        {"rut_funcionario", c.rutFuncionario},
        {"nombre_docente", c.nombreDocente}

    };
}


json::object serializar(
    const InscripcionAcademica& i
) {
    return {

        {"id_inscripcion", i.idInscripcion},

        {"creditos_cursados", i.creditosCursados},
        {"intentos_previos", i.intentosPrevios},

        {
            "resultado_academico",
            opcional(i.resultadoAcademico)
        },

        {"fecha_inscripcion", i.fechaInscripcion},

        {
            "fecha_retiro",
            opcional(i.fechaRetiro)
        },

        {"id_curso", i.idCurso},

        {"rut_estudiante", i.rutEstudiante},
        {"nombre_estudiante", i.nombreEstudiante},

        {"id_asignatura", i.idAsignatura},
        {"nombre_asignatura", i.nombreAsignatura}

    };
}


json::object serializar(
    const EvaluacionAcademica& e
) {
    return {

        {"id_evaluacion", e.idEvaluacion},
        {"nombre", e.nombre},
        {"tipo_evaluacion", e.tipoEvaluacion},

        {"fecha_inicio", e.fechaInicio},
        {"fecha_fin", e.fechaFin},

        {"ponderacion", e.ponderacion},

        {"id_curso", e.idCurso},

        {"id_asignatura", e.idAsignatura},
        {"nombre_asignatura", e.nombreAsignatura}

    };
}


json::object serializar(
    const ResultadoEvaluacion& r
) {
    return {

        {"id_inscripcion", r.idInscripcion},
        {"id_evaluacion", r.idEvaluacion},

        {
            "dia_entrega",
            opcional(r.diaEntrega)
        },

        {
            "calificacion",
            opcional(r.calificacion)
        },

        {
            "calificacion_transferida",
            r.calificacionTransferida
        },

        {"rut_estudiante", r.rutEstudiante},
        {"nombre_estudiante", r.nombreEstudiante},

        {"nombre_evaluacion", r.nombreEvaluacion},
        {"ponderacion", r.ponderacion},

        {"id_curso", r.idCurso}

    };
}


template <typename T>
json::array serializarLista(
    const std::vector<T>& datos
) {
    json::array lista;

    for (const auto& elemento : datos) {

        lista.push_back(
            serializar(elemento)
        );
    }

    return lista;
}


template <typename T>
Respuesta responderRegistro(
    const std::optional<T>& registro
) {
    if (!registro.has_value()) {

        return error(
            http::status::not_found,
            "Registro academico no encontrado."
        );
    }

    return responder(
        http::status::ok,
        serializar(registro.value())
    );
}


// ==================================================
// EXTRACCION DE DATOS
// ==================================================

PeriodoAcademico extraerPeriodo(
    const json::object& datos
) {
    PeriodoAcademico periodo;

    periodo.fechaInicio =
        texto(datos, "fecha_inicio");

    periodo.semestre =
        entero(datos, "semestre");

    return periodo;
}


CursoAcademico extraerCurso(
    const json::object& datos
) {
    CursoAcademico curso;

    curso.paralelo =
        entero(datos, "paralelo");

    curso.idAsignatura =
        texto(datos, "id_asignatura");

    curso.idPeriodo =
        texto(datos, "id_periodo");

    curso.rutFuncionario =
        texto(datos, "rut_funcionario");

    curso.estado = true;

    return curso;
}


InscripcionAcademica extraerInscripcion(
    const json::object& datos
) {
    InscripcionAcademica inscripcion;

    inscripcion.idCurso =
        texto(datos, "id_curso");

    inscripcion.rutEstudiante =
        texto(datos, "rut_estudiante");

    inscripcion.creditosCursados =
        entero(datos, "creditos_cursados");

    inscripcion.intentosPrevios =
        entero(datos, "intentos_previos");

    inscripcion.fechaInscripcion =
        texto(datos, "fecha_inscripcion");

    return inscripcion;
}


EvaluacionAcademica extraerEvaluacion(
    const json::object& datos
) {
    EvaluacionAcademica evaluacion;

    evaluacion.nombre =
        texto(datos, "nombre");

    evaluacion.tipoEvaluacion =
        texto(datos, "tipo_evaluacion");

    evaluacion.fechaInicio =
        texto(datos, "fecha_inicio");

    evaluacion.fechaFin =
        texto(datos, "fecha_fin");

    evaluacion.ponderacion =
        texto(datos, "ponderacion");

    evaluacion.idCurso =
        texto(datos, "id_curso");

    return evaluacion;
}


ResultadoEvaluacion extraerResultado(
    const json::object& datos
) {
    ResultadoEvaluacion resultado;

    resultado.diaEntrega =
        enteroOpcional(
            datos,
            "dia_entrega"
        );

    resultado.calificacion =
        textoOpcional(
            datos,
            "calificacion"
        );

    resultado.calificacionTransferida =
        booleano(
            datos,
            "calificacion_transferida"
        );

    return resultado;
}


// ==================================================
// CONTROLADOR DE PERIODOS
// ==================================================

Respuesta manejarPeriodos(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& partes
) {
    GestorOperativo gestor;

    const auto metodo = req.method();


    // GET /api/periodos

    if (
        partes.size() == 2 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "periodos:ver"
        );

        return responder(
            http::status::ok,
            serializarLista(
                gestor.periodos()
            )
        );
    }


    // GET /api/periodos/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "periodos:ver"
        );

        return responderRegistro(
            gestor.obtenerPeriodo(partes[2])
        );
    }


    // POST /api/periodos

    if (
        partes.size() == 2 &&
        metodo == http::verb::post
    ) {

        exigirAdministrador(
            usuario,
            "periodos:gestionar"
        );

        const auto datos =
            extraerPeriodo(
                leerCuerpo(req)
            );

        return resultadoOperacion(
            gestor.crearPeriodo(datos),
            "Periodo academico creado.",
            http::status::created
        );
    }


    // PUT /api/periodos/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::put
    ) {

        exigirAdministrador(
            usuario,
            "periodos:gestionar"
        );

        auto datos =
            extraerPeriodo(
                leerCuerpo(req)
            );

        datos.idPeriodo = partes[2];

        return resultadoOperacion(
            gestor.editarPeriodo(datos),
            "Periodo academico actualizado."
        );
    }


    return error(
        http::status::not_found,
        "Ruta de periodos no encontrada."
    );
}


// ==================================================
// CONTROLADOR DE CURSOS
// ==================================================

// ==================================================
// CONTROLADOR DE DOCENTES DISPONIBLES
// ==================================================

Respuesta manejarDocentes(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& partes
) {
    exigirAdministrador(
        usuario,
        "cursos:ver"
    );

    if (partes.size() != 2) {
        return error(
            http::status::not_found,
            "Ruta de docentes no encontrada."
        );
    }

    if (req.method() != http::verb::get) {

        auto res = error(
            http::status::method_not_allowed,
            "Metodo no permitido."
        );

        res.set(http::field::allow, "GET");

        return res;
    }

    GestorOperativo gestor;

    json::array lista;

    for (const auto& docente : gestor.docentes()) {

        lista.push_back(
            json::object{
                {"rut", docente.rut},
                {"nombre_docente", docente.nombreDocente}
            }
        );
    }

    return responder(
        http::status::ok,
        lista
    );
}


// ==================================================
// CONTROLADOR DE CURSOS
// ==================================================

Respuesta manejarCursos(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& partes,
    const std::map<
        std::string,
        std::string
    >& consulta
) {
    GestorOperativo gestor;

    const auto metodo = req.method();


    // GET /api/cursos

    if (
        partes.size() == 2 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "cursos:ver"
        );

        return responder(
            http::status::ok,

            serializarLista(
                limitarLista(
                    usuario,
                    consulta,
                    gestor.cursos(

                        parametro(
                            consulta,
                            "id_periodo"
                        ),

                        parametro(
                            consulta,
                            "id_asignatura"
                        ),

                        parametro(
                            consulta,
                            "rut_funcionario"
                        )
                    ),
                    &CursoAcademico::idCurso,
                    &AlcanceCarrera::cursosVisibles
                )
            )
        );
    }


    // GET /api/cursos/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "cursos:ver"
        );

        AlcanceCarrera(usuario).exigirLecturaCurso(partes[2]);

        return responderRegistro(
            gestor.obtenerCurso(partes[2])
        );
    }


    // POST /api/cursos

    if (
        partes.size() == 2 &&
        metodo == http::verb::post
    ) {

        exigirAdministrador(
            usuario,
            "cursos:crear"
        );

        const auto datos =
            extraerCurso(
                leerCuerpo(req)
            );

        AlcanceCarrera(usuario).exigirAsignatura(
            datos.idAsignatura
        );

        return resultadoOperacion(
            gestor.crearCurso(datos),
            "Curso creado correctamente.",
            http::status::created
        );
    }


    // PUT /api/cursos/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::put
    ) {

        exigirAdministrador(
            usuario,
            "cursos:editar"
        );

        auto datos =
            extraerCurso(
                leerCuerpo(req)
            );

        datos.idCurso = partes[2];

        const AlcanceCarrera alcance(usuario);

        alcance.exigirCurso(datos.idCurso);
        alcance.exigirAsignatura(datos.idAsignatura);

        return resultadoOperacion(
            gestor.editarCurso(datos),
            "Curso actualizado correctamente."
        );
    }


    // PATCH /api/cursos/:id/cerrar

    if (
        partes.size() == 4 &&
        partes[3] == "cerrar" &&
        metodo == http::verb::patch
    ) {

        exigirAdministrador(
            usuario,
            "cursos:cerrar"
        );

        exigirAccesoCurso(usuario, partes[2]);

        return resultadoOperacion(
            gestor.cerrarCurso(partes[2]),
            "Curso cerrado correctamente."
        );
    }


    return error(
        http::status::not_found,
        "Ruta de cursos no encontrada."
    );
}


// ==================================================
// CONTROLADOR DE INSCRIPCIONES
// ==================================================

Respuesta manejarInscripciones(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& partes,
    const std::map<
        std::string,
        std::string
    >& consulta
) {
    GestorOperativo gestor;

    const auto metodo = req.method();


    // GET /api/inscripciones

    if (
        partes.size() == 2 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "inscripciones:ver"
        );

        const std::string rut =
            limitarEstudiante(

                usuario,

                parametro(
                    consulta,
                    "rut_estudiante"
                )
            );

        return responder(
            http::status::ok,

            serializarLista(
                limitarLista(
                    usuario,
                    consulta,
                    gestor.inscripciones(

                        parametro(
                            consulta,
                            "id_curso"
                        ),

                        rut
                    ),
                    &InscripcionAcademica::idInscripcion,
                    &AlcanceCarrera::inscripcionesVisibles
                )
            )
        );
    }


    // GET /api/inscripciones/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "inscripciones:ver"
        );

        if (!esPersonal(usuario)) {
            rutEstudianteActual(usuario);
        }

        const auto registro =
            gestor.obtenerInscripcion(
                partes[2]
            );

        if (!registro.has_value()) {

            return error(
                http::status::not_found,
                "Inscripcion no encontrada."
            );
        }

        exigirTitular(
            usuario,
            registro->rutEstudiante
        );

        AlcanceCarrera(usuario).exigirInscripcion(
            registro->idInscripcion
        );

        return responderRegistro(registro);
    }


    // POST /api/inscripciones

    if (
        partes.size() == 2 &&
        metodo == http::verb::post
    ) {

        exigirAdministrador(
            usuario,
            "inscripciones:gestionar"
        );

        const auto datos =
            extraerInscripcion(
                leerCuerpo(req)
            );

        const AlcanceCarrera alcance(usuario);

        alcance.exigirEstudiante(datos.rutEstudiante);
        alcance.exigirCurso(datos.idCurso);

        return resultadoOperacion(
            gestor.crearInscripcion(datos),
            "Inscripcion academica registrada.",
            http::status::created
        );
    }


    // PATCH /api/inscripciones/:id/retirar

    if (
        partes.size() == 4 &&
        partes[3] == "retirar" &&
        metodo == http::verb::patch
    ) {

        exigirAdministrador(
            usuario,
            "inscripciones:gestionar"
        );

        const auto datos =
            leerCuerpo(req);

        AlcanceCarrera(usuario).exigirInscripcion(partes[2]);

        return resultadoOperacion(

            gestor.retirarInscripcion(

                partes[2],

                texto(
                    datos,
                    "fecha_retiro"
                )
            ),

            "Retiro academico registrado."
        );
    }


    return error(
        http::status::not_found,
        "Ruta de inscripciones no encontrada."
    );
}


// ==================================================
// CONTROLADOR DE EVALUACIONES
// ==================================================

Respuesta manejarEvaluaciones(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& partes,
    const std::map<
        std::string,
        std::string
    >& consulta
) {
    GestorEvaluaciones gestor;

    const auto metodo = req.method();


    // GET /api/evaluaciones?id_curso=...

    if (
        partes.size() == 2 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "evaluaciones:ver"
        );

        const std::string idCurso =
            parametro(
                consulta,
                "id_curso"
            );

        if (idCurso.empty()) {

            throw std::invalid_argument(
                "El parametro id_curso es obligatorio."
            );
        }

        exigirAccesoCurso(
            usuario,
            idCurso,
            true
        );

        return responder(
            http::status::ok,

            serializarLista(
                gestor.evaluaciones(idCurso)
            )
        );
    }


    // GET /api/evaluaciones/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "evaluaciones:ver"
        );

        if (!esPersonal(usuario)) {
            rutEstudianteActual(usuario);
        }

        const auto registro =
            gestor.obtenerEvaluacion(
                partes[2]
            );

        if (!registro.has_value()) {

            return error(
                http::status::not_found,
                "Evaluacion no encontrada."
            );
        }

        exigirAccesoCurso(
            usuario,
            registro->idCurso,
            true
        );

        return responderRegistro(registro);
    }


    // POST /api/evaluaciones

    if (
        partes.size() == 2 &&
        metodo == http::verb::post
    ) {

        exigirAdministrador(
            usuario,
            "evaluaciones:crear"
        );

        const auto datos =
            extraerEvaluacion(
                leerCuerpo(req)
            );

        exigirAccesoCurso(usuario, datos.idCurso);

        return resultadoOperacion(
            gestor.crearEvaluacion(datos),
            "Evaluacion creada correctamente.",
            http::status::created
        );
    }


    // PUT /api/evaluaciones/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::put
    ) {

        exigirAdministrador(
            usuario,
            "evaluaciones:editar"
        );

        auto datos =
            extraerEvaluacion(
                leerCuerpo(req)
            );

        datos.idEvaluacion = partes[2];

        exigirAccesoEvaluacion(usuario, partes[2]);

        if (!datos.idCurso.empty()) {
            exigirAccesoCurso(usuario, datos.idCurso);
        }

        return resultadoOperacion(
            gestor.editarEvaluacion(datos),
            "Evaluacion actualizada."
        );
    }


    // DELETE /api/evaluaciones/:id

    if (
        partes.size() == 3 &&
        metodo == http::verb::delete_
    ) {

        exigirAdministrador(
            usuario,
            "evaluaciones:eliminar"
        );

        exigirAccesoEvaluacion(usuario, partes[2]);

        return resultadoOperacion(
            gestor.eliminarEvaluacion(partes[2]),
            "Evaluacion eliminada."
        );
    }


    return error(
        http::status::not_found,
        "Ruta de evaluaciones no encontrada."
    );
}


// ==================================================
// CONTROLADOR DE CALIFICACIONES
// ==================================================

Respuesta manejarCalificaciones(
    const Solicitud& req,
    const Usuario& usuario,
    const std::vector<std::string>& partes,
    const std::map<
        std::string,
        std::string
    >& consulta
) {
    GestorEvaluaciones gestor;

    const auto metodo = req.method();


    // GET /api/calificaciones

    if (
        partes.size() == 2 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "calificaciones:ver"
        );

        const std::string rut =
            limitarEstudiante(

                usuario,

                parametro(
                    consulta,
                    "rut_estudiante"
                )
            );

        return responder(
            http::status::ok,

            serializarLista(
                limitarLista(
                    usuario,
                    consulta,
                    gestor.resultados(

                        parametro(
                            consulta,
                            "id_curso"
                        ),

                        parametro(
                            consulta,
                            "id_evaluacion"
                        ),

                        parametro(
                            consulta,
                            "id_inscripcion"
                        ),

                        rut
                    ),
                    &ResultadoEvaluacion::idInscripcion,
                    &AlcanceCarrera::inscripcionesVisibles
                )
            )
        );
    }


    // GET /api/calificaciones/:inscripcion/:evaluacion

    if (
        partes.size() == 4 &&
        metodo == http::verb::get
    ) {

        exigirPermiso(
            usuario,
            "calificaciones:ver"
        );

        if (!esPersonal(usuario)) {
            rutEstudianteActual(usuario);
        }

        const auto registro =
            gestor.obtenerResultado(
                partes[2],
                partes[3]
            );

        if (!registro.has_value()) {

            return error(
                http::status::not_found,
                "Calificacion no encontrada."
            );
        }

        exigirTitular(
            usuario,
            registro->rutEstudiante
        );

        AlcanceCarrera(usuario).exigirInscripcion(
            registro->idInscripcion
        );

        return responderRegistro(registro);
    }


    // POST /api/calificaciones

    if (
        partes.size() == 2 &&
        metodo == http::verb::post
    ) {

        exigirAdministrador(
            usuario,
            "calificaciones:registrar"
        );

        const auto cuerpo =
            leerCuerpo(req);

        auto datos =
            extraerResultado(cuerpo);

        datos.idInscripcion =
            texto(
                cuerpo,
                "id_inscripcion"
            );

        datos.idEvaluacion =
            texto(
                cuerpo,
                "id_evaluacion"
            );

        exigirAccesoEvaluacion(usuario, datos.idEvaluacion);

        AlcanceCarrera(usuario).exigirInscripcion(
            datos.idInscripcion
        );

        return resultadoOperacion(
            gestor.registrarResultado(datos),
            "Calificacion registrada.",
            http::status::created
        );
    }


    // PUT /api/calificaciones/:inscripcion/:evaluacion

    if (
        partes.size() == 4 &&
        metodo == http::verb::put
    ) {

        exigirAdministrador(
            usuario,
            "calificaciones:editar"
        );

        auto datos =
            extraerResultado(
                leerCuerpo(req)
            );

        datos.idInscripcion = partes[2];

        datos.idEvaluacion = partes[3];

        exigirAccesoEvaluacion(usuario, partes[3]);

        AlcanceCarrera(usuario).exigirInscripcion(partes[2]);

        return resultadoOperacion(
            gestor.editarResultado(datos),
            "Calificacion actualizada."
        );
    }


    // DELETE /api/calificaciones/:inscripcion/:evaluacion

    if (
        partes.size() == 4 &&
        metodo == http::verb::delete_
    ) {

        exigirAdministrador(
            usuario,
            "calificaciones:eliminar"
        );

        exigirAccesoEvaluacion(usuario, partes[3]);

        AlcanceCarrera(usuario).exigirInscripcion(partes[2]);

        return resultadoOperacion(

            gestor.eliminarResultado(
                partes[2],
                partes[3]
            ),

            "Calificacion eliminada."
        );
    }


    return error(
        http::status::not_found,
        "Ruta de calificaciones no encontrada."
    );
}


// ==================================================
// DISTRIBUCION DE SOLICITUDES
// ==================================================

Respuesta distribuir(
    const Solicitud& req
) {
    PeticionBeast peticion(req);

    Usuario usuario =
        peticion.usuarioActual();

    usuario.asegurarActivo();

    if (usuario.debeCambiarContrasena()) {

        throw AccesoDenegado(
            "Debes cambiar tu contrasena provisional."
        );
    }

    const std::string destino(
        req.target().data(),
        req.target().size()
    );

    const auto partes =
        segmentos(
            extraerRutaSinQuery(destino)
        );

    const auto consulta =
        parametrosConsulta(destino);


    if (
        partes.size() < 2 ||
        partes[0] != "api"
    ) {

        return error(
            http::status::not_found,
            "Ruta no encontrada."
        );
    }


    if (partes[1] == "periodos") {

        return manejarPeriodos(
            req,
            usuario,
            partes
        );
    }


    if (partes[1] == "docentes") {

        return manejarDocentes(
            req,
            usuario,
            partes
        );
    }


    if (partes[1] == "cursos") {

        return manejarCursos(
            req,
            usuario,
            partes,
            consulta
        );
    }


    if (partes[1] == "inscripciones") {

        return manejarInscripciones(
            req,
            usuario,
            partes,
            consulta
        );
    }


    if (partes[1] == "evaluaciones") {

        return manejarEvaluaciones(
            req,
            usuario,
            partes,
            consulta
        );
    }


    if (partes[1] == "calificaciones") {

        return manejarCalificaciones(
            req,
            usuario,
            partes,
            consulta
        );
    }


    return error(
        http::status::not_found,
        "Ruta academica no encontrada."
    );
}

}


// ==================================================
// IMPLEMENTACION DEL CONTROLADOR
// ==================================================

bool ControladorAcademicoOperativo::puedeManejar(
    const std::string& ruta
) const {

    const std::string limpia =
        extraerRutaSinQuery(ruta);

    return

        empiezaConRuta(
            limpia,
            "/api/periodos"
        ) ||

        empiezaConRuta(
            limpia,
            "/api/docentes"
        ) ||

        empiezaConRuta(
            limpia,
            "/api/cursos"
        ) ||

        empiezaConRuta(
            limpia,
            "/api/inscripciones"
        ) ||

        empiezaConRuta(
            limpia,
            "/api/evaluaciones"
        ) ||

        empiezaConRuta(
            limpia,
            "/api/calificaciones"
        );
}


http::response<http::string_body>
ControladorAcademicoOperativo::manejar(
    const http::request<
        http::string_body
    >& req
) {

    Respuesta res;

    try {

        res = distribuir(req);

    } catch (const ErrorDeNegocio& e) {

        res = error(

            static_cast<http::status>(
                e.codigoHttp()
            ),

            e.mensaje()
        );

    } catch (const ErrorBaseDatos& e) {

        std::cerr

            << "Error PostgreSQL. SQLSTATE: "

            << e.codigoSQL

            << '\n';


        if (e.codigoSQL.rfind("08", 0) == 0) {

            res = error(
                http::status::service_unavailable,
                "Base de datos no disponible."
            );

        } else if (e.codigoSQL == "23505") {

            res = error(
                http::status::conflict,
                "El registro ya existe."
            );

        } else if (

            e.codigoSQL.rfind("23", 0) == 0 ||

            e.codigoSQL.rfind("22", 0) == 0 ||

            e.codigoSQL == "P0001"

        ) {

            res = error(
                http::status::bad_request,
                "La operacion incumple una "
                "restriccion academica."
            );

        } else {

            res = error(
                http::status::internal_server_error,
                "Error interno de base de datos."
            );
        }

    } catch (const std::invalid_argument& e) {

        res = error(
            http::status::bad_request,
            e.what()
        );

    } catch (const std::exception&) {

        std::cerr
            << "Error interno del controlador academico."
            << '\n';

        res = error(
            http::status::internal_server_error,
            "Error interno del servidor."
        );
    }

    res.version(req.version());

    aplicarCors(res);

    return res;
}