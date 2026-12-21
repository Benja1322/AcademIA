#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>

#include "modelos/Usuario.h"


// ==================================================
// ALCANCE POR CARRERA DEL JEFE DE CARRERA
// ==================================================
//
// Unica fuente de la regla de acceso por carrera. Se aplica
// en el backend, tanto en lectura como en escritura.
//
// - Solo limita al Jefe de Carrera. Para los demas roles,
//   limitado() es false y ninguna comprobacion restringe.
// - Las carreras salen de academia.carrera_funcionario con
//   el cargo "Jefe de Carrera" del titular de la cuenta.
//   Sin carrera asociada, el acceso se deniega.
// - Estudiante en alcance: su trayectoria vigente (o la mas
//   reciente, si no tiene una abierta) es de una carrera propia.
// - Estudiante sin ninguna malla: visible solamente para
//   poder asignarle una (excepcion configurable).
// - Curso en alcance: su asignatura esta en alguna malla de
//   una carrera propia. En los ramos compartidos, solo se
//   accede a los estudiantes propios.
// - Tambien puede leer (no modificar) los cursos de otra
//   carrera en los que esten inscritos sus estudiantes
//   (excepcion configurable).
// - Si la cuenta tambien es Docente, conserva los cursos
//   que dicta (excepcion configurable).
//
// Las tres excepciones se configuran en PoliticaAlcanceCarrera
// y estan documentadas en docs/ALCANCE_JEFE_CARRERA.md.
//
// Cuando el registro consultado no existe, las comprobaciones
// no fallan: el controlador responde igual que antes.

class AlcanceCarrera {

public:

    explicit AlcanceCarrera(const Usuario& usuario);

    // Filtro voluntario por una carrera (parametro id_carrera).
    // Un jefe solo puede elegir una propia; el Administrador,
    // cualquiera. Para los demas roles no tiene efecto.
    void restringir(const std::string& idCarrera);

    // Indica si el usuario esta restringido a sus carreras.
    bool limitado() const { return limitado_; }

    // Identificadores de las carreras del jefe.
    const std::set<std::string>& carreras() const {
        return carreras_;
    }

    // ==========================================
    // COMPROBACIONES (lanzan AccesoDenegado)
    // ==========================================

    void exigirCarrera(const std::string& idCarrera) const;
    void exigirMalla(const std::string& idMalla) const;
    void exigirTrayectoria(const std::string& idEstudianteMalla) const;
    void exigirAsignatura(const std::string& idAsignatura) const;

    void exigirEstudiante(const std::string& rut) const;

    // Tambien admite a quien aun no tiene ninguna malla.
    void exigirEstudianteOSinMalla(const std::string& rut) const;

    // Modificar un curso.
    void exigirCurso(const std::string& idCurso) const;

    // Consultar un curso.
    void exigirLecturaCurso(const std::string& idCurso) const;

    void exigirEvaluacion(const std::string& idEvaluacion) const;
    void exigirInscripcion(const std::string& idInscripcion) const;

    // ==========================================
    // FILTRO DE LISTAS
    // ==========================================

    std::set<std::string> cursosVisibles() const;
    std::set<std::string> inscripcionesVisibles() const;

    // ==========================================
    // PARAMETROS PARA CONSULTAS SQL
    // ==========================================

    // Carreras como literal de arreglo: "{1,2}".
    // std::nullopt cuando no hay restriccion.
    std::optional<std::string> parametroCarreras() const;

    // RUT propio cuando ademas dicta cursos.
    std::optional<std::string> parametroDocente() const;

    // ==========================================
    // CONDICIONES SQL REUTILIZABLES
    // ==========================================
    //
    // "carreras" es el marcador del arreglo ("$1"), que no
    // debe ser nulo. "docente" puede ser nulo. Los demas son
    // expresiones escritas en el codigo, nunca datos externos.

    // Carrera de la trayectoria vigente o mas reciente.
    static std::string sqlCarreraEstudiante(
        const std::string& rut
    );

    static std::string sqlEstudiante(
        const std::string& rut,
        const std::string& carreras
    );

    static std::string sqlSinMalla(
        const std::string& rut
    );

    // sqlSinMalla si la politica permite ver a los estudiantes
    // sin malla; "FALSE" si no.
    static std::string sqlExcepcionSinMalla(
        const std::string& rut
    );

    static std::string sqlAsignatura(
        const std::string& idAsignatura,
        const std::string& carreras
    );

    // Curso con alias "c" de academia.curso.
    static std::string sqlCurso(
        const std::string& carreras,
        const std::string& docente
    );

    static std::string sqlLecturaCurso(
        const std::string& carreras,
        const std::string& docente
    );

private:

    bool administrador_ = false;
    bool limitado_ = false;
    std::set<std::string> carreras_;
    std::optional<std::string> docente_;

    // Deniega si el registro existe y no esta en alcance.
    void exigir(
        const std::string& origen,
        const std::string& condicion,
        const std::string& valor,
        const std::string& mensaje
    ) const;

    std::set<std::string> listar(
        const std::string& sql
    ) const;

    std::vector<std::optional<std::string>> parametros() const;
};


// Quitar de una lista los elementos que no esten permitidos.
template <typename T, typename Campo>
std::vector<T> filtrarPorAlcance(
    std::vector<T> lista,
    const std::set<std::string>& permitidos,
    Campo campo
) {

    std::erase_if(
        lista,
        [&](const T& elemento) {
            return permitidos.count(elemento.*campo) == 0;
        }
    );

    return lista;
}
