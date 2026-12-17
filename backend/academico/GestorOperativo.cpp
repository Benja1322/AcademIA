
#include "GestorOperativo.hpp"
#include "../util/ValidadorRut.hpp"

#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <charconv>
#include <system_error>
#include <cstddef>


namespace {

    // ==============================================
    // FUNCIONES AUXILIARES
    // ==============================================

    std::string recortar(const std::string& valor) {

        const auto inicio =
            valor.find_first_not_of(" \t\r\n");

        if (inicio == std::string::npos) {
            return "";
        }

        const auto fin =
            valor.find_last_not_of(" \t\r\n");

        return valor.substr(
            inicio,
            fin - inicio + 1
        );
    }


    std::size_t longitudTexto(
        const std::string& valor
    ) {

        std::size_t longitud = 0;

        for (unsigned char caracter : valor) {

            if ((caracter & 0xC0) != 0x80) {
                ++longitud;
            }
        }

        return longitud;
    }


    void requerido(
        const std::string& valor,
        std::size_t maximo,
        const std::string& campo
    ) {

        if (
            recortar(valor).empty() ||
            valor.find('\0') != std::string::npos ||
            longitudTexto(valor) > maximo
        ) {
            throw std::invalid_argument(
                campo + " no es valido."
            );
        }
    }


    void identificadorValido(
        const std::string& identificador,
        const std::string& campo
    ) {

        if (
            identificador.empty() ||
            identificador.front() < '1' ||
            identificador.front() > '9'
        ) {
            throw std::invalid_argument(
                campo + " no es valido."
            );
        }

        int numero = 0;

        const char* inicio =
            identificador.data();

        const char* fin =
            inicio + identificador.size();

        const auto resultado =
            std::from_chars(inicio, fin, numero);

        if (
            resultado.ec != std::errc{} ||
            resultado.ptr != fin ||
            numero <= 0
        ) {
            throw std::invalid_argument(
                campo + " no es valido."
            );
        }
    }


    void enteroValido(
        int valor,
        int minimo,
        int maximo,
        const std::string& campo
    ) {

        if (valor < minimo || valor > maximo) {

            throw std::invalid_argument(
                campo + " fuera del rango permitido."
            );
        }
    }


    std::string normalizarRut(
        const std::string& rut
    ) {

        const std::string normalizado =
            ValidadorRut::normalizar(rut);

        if (!ValidadorRut::validar(normalizado)) {

            throw std::invalid_argument(
                "RUT no valido."
            );
        }

        return normalizado;
    }


    bool esBisiesto(int anio) {

        return
            (anio % 400 == 0) ||
            (
                anio % 4 == 0 &&
                anio % 100 != 0
            );
    }


    bool fechaISOValida(
        const std::string& fecha
    ) {

        if (
            fecha.size() != 10 ||
            fecha[4] != '-' ||
            fecha[7] != '-'
        ) {
            return false;
        }

        for (
            std::size_t i = 0;
            i < fecha.size();
            ++i
        ) {

            if (i == 4 || i == 7) {
                continue;
            }

            if (
                fecha[i] < '0' ||
                fecha[i] > '9'
            ) {
                return false;
            }
        }

        const int anio =
            std::stoi(fecha.substr(0, 4));

        const int mes =
            std::stoi(fecha.substr(5, 2));

        const int dia =
            std::stoi(fecha.substr(8, 2));

        if (
            anio < 1 ||
            mes < 1 ||
            mes > 12 ||
            dia < 1
        ) {
            return false;
        }

        const int diasPorMes[] = {

            31, 28, 31, 30,
            31, 30, 31, 31,
            30, 31, 30, 31
        };

        int maximo = diasPorMes[mes - 1];

        if (mes == 2 && esBisiesto(anio)) {
            maximo = 29;
        }

        return dia <= maximo;
    }


    void validarFecha(
        const std::string& fecha,
        const std::string& campo
    ) {

        if (!fechaISOValida(fecha)) {

            throw std::invalid_argument(
                campo +
                " debe ser una fecha valida "
                "con formato YYYY-MM-DD."
            );
        }
    }


    // ==============================================
    // VALIDACION DE PERIODOS
    // ==============================================

    void validarPeriodo(
        const PeriodoAcademico& periodo
    ) {

        validarFecha(
            periodo.fechaInicio,
            "Fecha de inicio"
        );

        enteroValido(
            periodo.semestre,
            1,
            2,
            "Semestre"
        );
    }


    // ==============================================
    // VALIDACION DE CURSOS
    // ==============================================

    void validarCurso(
        const CursoAcademico& curso
    ) {

        enteroValido(
            curso.paralelo,
            1,
            32767,
            "Paralelo"
        );

        requerido(
            curso.idAsignatura,
            30,
            "Codigo de asignatura"
        );

        identificadorValido(
            curso.idPeriodo,
            "Identificador del periodo"
        );

        if (!ValidadorRut::validar(
                curso.rutFuncionario
            )) {

            throw std::invalid_argument(
                "RUT del docente no valido."
            );
        }
    }


    // ==============================================
    // VALIDACION DE INSCRIPCIONES
    // ==============================================

    void validarInscripcion(
        const InscripcionAcademica& inscripcion
    ) {

        identificadorValido(
            inscripcion.idCurso,
            "Identificador del curso"
        );

        if (!ValidadorRut::validar(
                inscripcion.rutEstudiante
            )) {

            throw std::invalid_argument(
                "RUT del estudiante no valido."
            );
        }

        enteroValido(
            inscripcion.creditosCursados,
            1,
            32767,
            "Creditos cursados"
        );

        enteroValido(
            inscripcion.intentosPrevios,
            0,
            32767,
            "Intentos previos"
        );

        validarFecha(
            inscripcion.fechaInscripcion,
            "Fecha de inscripcion"
        );
    }

}


// ==================================================
// PERIODOS ACADEMICOS
// ==================================================


std::vector<PeriodoAcademico>
GestorOperativo::periodos() const {

    return repo_.periodos();
}


std::optional<PeriodoAcademico>
GestorOperativo::obtenerPeriodo(
    const std::string& idPeriodo
) const {

    identificadorValido(
        idPeriodo,
        "Identificador del periodo"
    );

    return repo_.obtenerPeriodo(idPeriodo);
}


bool GestorOperativo::crearPeriodo(
    const PeriodoAcademico& periodo
) const {

    PeriodoAcademico datos = periodo;

    datos.idPeriodo.clear();

    datos.fechaInicio =
        recortar(datos.fechaInicio);

    validarPeriodo(datos);

    return repo_.crearPeriodo(datos);
}


bool GestorOperativo::editarPeriodo(
    const PeriodoAcademico& periodo
) const {

    PeriodoAcademico datos = periodo;

    identificadorValido(
        datos.idPeriodo,
        "Identificador del periodo"
    );

    datos.fechaInicio =
        recortar(datos.fechaInicio);

    validarPeriodo(datos);

    return repo_.editarPeriodo(datos);
}


// ==================================================
// DOCENTES DISPONIBLES
// ==================================================


std::vector<DocenteDisponible>
GestorOperativo::docentes() const {

    return repo_.docentes();
}


// ==================================================
// CURSOS
// ==================================================


std::vector<CursoAcademico>
GestorOperativo::cursos(
    const std::string& idPeriodo,
    const std::string& idAsignatura,
    const std::string& rutFuncionario
) const {

    std::string periodo =
        recortar(idPeriodo);

    std::string asignatura =
        recortar(idAsignatura);

    std::string funcionario =
        recortar(rutFuncionario);


    if (!periodo.empty()) {

        identificadorValido(
            periodo,
            "Identificador del periodo"
        );
    }


    if (!asignatura.empty()) {

        requerido(
            asignatura,
            30,
            "Codigo de asignatura"
        );
    }


    if (!funcionario.empty()) {

        funcionario =
            normalizarRut(funcionario);
    }


    return repo_.cursos(
        periodo,
        asignatura,
        funcionario
    );
}


std::optional<CursoAcademico>
GestorOperativo::obtenerCurso(
    const std::string& idCurso
) const {

    identificadorValido(
        idCurso,
        "Identificador del curso"
    );

    return repo_.obtenerCurso(idCurso);
}


bool GestorOperativo::crearCurso(
    const CursoAcademico& curso
) const {

    CursoAcademico datos = curso;

    datos.idCurso.clear();

    datos.estado = true;

    datos.idAsignatura =
        recortar(datos.idAsignatura);

    datos.idPeriodo =
        recortar(datos.idPeriodo);

    datos.rutFuncionario =
        normalizarRut(datos.rutFuncionario);

    validarCurso(datos);

    return repo_.crearCurso(datos);
}


bool GestorOperativo::editarCurso(
    const CursoAcademico& curso
) const {

    CursoAcademico datos = curso;

    identificadorValido(
        datos.idCurso,
        "Identificador del curso"
    );

    datos.idAsignatura =
        recortar(datos.idAsignatura);

    datos.idPeriodo =
        recortar(datos.idPeriodo);

    datos.rutFuncionario =
        normalizarRut(datos.rutFuncionario);

    validarCurso(datos);

    // El estado no se modifica mediante
    // la edicion de los datos del curso.

    return repo_.editarCurso(datos);
}


bool GestorOperativo::cerrarCurso(
    const std::string& idCurso
) const {

    identificadorValido(
        idCurso,
        "Identificador del curso"
    );

    // PostgreSQL verifica las condiciones
    // necesarias para cerrar el curso.

    return repo_.cerrarCurso(idCurso);
}


// ==================================================
// INSCRIPCIONES ACADEMICAS
// ==================================================


std::vector<InscripcionAcademica>
GestorOperativo::inscripciones(
    const std::string& idCurso,
    const std::string& rutEstudiante
) const {

    std::string curso =
        recortar(idCurso);

    std::string estudiante =
        recortar(rutEstudiante);


    if (!curso.empty()) {

        identificadorValido(
            curso,
            "Identificador del curso"
        );
    }


    if (!estudiante.empty()) {

        estudiante =
            normalizarRut(estudiante);
    }


    return repo_.inscripciones(
        curso,
        estudiante
    );
}


std::optional<InscripcionAcademica>
GestorOperativo::obtenerInscripcion(
    const std::string& idInscripcion
) const {

    identificadorValido(
        idInscripcion,
        "Identificador de la inscripcion"
    );

    return repo_.obtenerInscripcion(idInscripcion);
}


bool GestorOperativo::crearInscripcion(
    const InscripcionAcademica& inscripcion
) const {

    InscripcionAcademica datos = inscripcion;

    datos.idInscripcion.clear();

    datos.idCurso =
        recortar(datos.idCurso);

    datos.rutEstudiante =
        normalizarRut(datos.rutEstudiante);

    datos.fechaInscripcion =
        recortar(datos.fechaInscripcion);

    // Una inscripcion nueva no puede
    // comenzar aprobada, reprobada o retirada.

    datos.resultadoAcademico.reset();

    datos.fechaRetiro.reset();

    validarInscripcion(datos);

    return repo_.crearInscripcion(datos);
}


bool GestorOperativo::retirarInscripcion(
    const std::string& idInscripcion,
    const std::string& fechaRetiro
) const {

    identificadorValido(
        idInscripcion,
        "Identificador de la inscripcion"
    );

    const std::string fecha =
        recortar(fechaRetiro);

    validarFecha(
        fecha,
        "Fecha de retiro"
    );

    // El repositorio verifica que el curso
    // siga activo y que la fecha de retiro
    // no sea anterior a la inscripcion.

    return repo_.retirarInscripcion(
        idInscripcion,
        fecha
    );
}
