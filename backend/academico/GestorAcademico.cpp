#include "GestorAcademico.hpp"
#include "../util/ValidadorRut.hpp"

#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <charconv>
#include <system_error>
#include <cstddef>

namespace {

    // Eliminar espacios al inicio y al final.
    std::string recortar(const std::string& texto) {

        const auto inicio =
            texto.find_first_not_of(" \t\r\n");

        if (inicio == std::string::npos) {
            return "";
        }

        const auto fin =
            texto.find_last_not_of(" \t\r\n");

        return texto.substr(inicio, fin - inicio + 1);
    }


    // Contar caracteres UTF-8.
    std::size_t longitudTexto(
        const std::string& texto
    ) {

        std::size_t longitud = 0;

        for (unsigned char caracter : texto) {

            if ((caracter & 0xC0) != 0x80) {
                ++longitud;
            }
        }

        return longitud;
    }


    // Validar campos obligatorios.
    void requerido(
        const std::string& valor,
        std::size_t longitudMaxima,
        const std::string& campo
    ) {

        if (recortar(valor).empty()) {

            throw std::invalid_argument(
                campo + " es obligatorio"
            );
        }

        if (valor.find('\0') != std::string::npos) {

            throw std::invalid_argument(
                campo + " contiene caracteres invalidos"
            );
        }

        if (longitudTexto(valor) > longitudMaxima) {

            throw std::invalid_argument(
                campo + " supera la longitud permitida"
            );
        }
    }


    // Validar identificadores numericos.
    void identificadorValido(
        const std::string& id,
        const std::string& campo
    ) {

        if (id.empty() || id.front() == '0') {

            throw std::invalid_argument(
                campo + " invalido"
            );
        }

        for (char caracter : id) {

            if (caracter < '0' || caracter > '9') {

                throw std::invalid_argument(
                    campo + " debe ser numerico"
                );
            }
        }

        int numero = 0;

        const auto resultado = std::from_chars(
            id.data(),
            id.data() + id.size(),
            numero
        );

        if (
            resultado.ec != std::errc{} ||
            resultado.ptr != id.data() + id.size() ||
            numero <= 0
        ) {

            throw std::invalid_argument(
                campo + " fuera de rango"
            );
        }
    }


    // Validar valores enteros.
    void enteroValido(
        int valor,
        int minimo,
        int maximo,
        const std::string& campo
    ) {

        if (valor < minimo || valor > maximo) {

            throw std::invalid_argument(
                campo + " fuera de rango"
            );
        }
    }


    // Validar y normalizar RUT.
    std::string normalizarRut(
        const std::string& rut
    ) {

        const std::string normalizado =
            ValidadorRut::normalizar(recortar(rut));

        if (!ValidadorRut::validar(normalizado)) {

            throw std::invalid_argument(
                "RUT invalido"
            );
        }

        return normalizado;
    }


    // Determinar si un anio es bisiesto.
    bool esBisiesto(int anio) {

        return (
            anio % 400 == 0 ||
            (
                anio % 4 == 0 &&
                anio % 100 != 0
            )
        );
    }


    // Validar fechas con formato YYYY-MM-DD.
    bool fechaISO(const std::string& fecha) {

        if (
            fecha.size() != 10 ||
            fecha[4] != '-' ||
            fecha[7] != '-'
        ) {
            return false;
        }

        for (std::size_t i = 0; i < fecha.size(); ++i) {

            if (i == 4 || i == 7) {
                continue;
            }

            if (fecha[i] < '0' || fecha[i] > '9') {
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

        int maximoDias = diasPorMes[mes - 1];

        if (mes == 2 && esBisiesto(anio)) {
            maximoDias = 29;
        }

        return dia <= maximoDias;
    }


    // Validar codigo institucional.
    void codigoAsignaturaValido(
        const std::string& idAsignatura
    ) {

        requerido(
            idAsignatura,
            30,
            "Identificador de asignatura"
        );
    }


    // Validar datos de una asignatura.
    void validarAsignatura(
        const Asignatura& asignatura
    ) {

        codigoAsignaturaValido(
            asignatura.idAsignatura
        );

        requerido(
            asignatura.nombre,
            150,
            "Nombre de asignatura"
        );

        enteroValido(
            asignatura.creditos,
            1,
            32767,
            "Cantidad de creditos"
        );
    }


    // Validar datos de una malla curricular.
    void validarMalla(
        const MallaCurricular& malla
    ) {

        identificadorValido(
            malla.idCarrera,
            "Identificador de carrera"
        );

        requerido(
            malla.nombre,
            150,
            "Nombre de malla curricular"
        );

        enteroValido(
            malla.anioVigencia,
            1900,
            2200,
            "Anio de vigencia"
        );

        enteroValido(
            malla.cantidadSemestres,
            1,
            32767,
            "Cantidad de semestres"
        );
    }


    // Determinar si el estado mantiene
    // abierta la trayectoria.
    bool estadoAbierto(
        const std::string& estado
    ) {

        return (
            estado == "Activo" ||
            estado == "Suspendido"
        );
    }


    // Determinar si el estado cierra
    // la trayectoria.
    bool estadoCerrado(
        const std::string& estado
    ) {

        return (
            estado == "Retirado" ||
            estado == "Egresado" ||
            estado == "Transferido"
        );
    }

}


// ==================================================
// ASIGNATURAS
// ==================================================

std::vector<Asignatura>
GestorAcademico::asignaturas() const {

    return repo_.asignaturas();
}


std::optional<Asignatura>
GestorAcademico::obtenerAsignatura(
    const std::string& idAsignatura
) const {

    const std::string id =
        recortar(idAsignatura);

    codigoAsignaturaValido(id);

    return repo_.obtenerAsignatura(id);
}


bool GestorAcademico::crearAsignatura(
    const Asignatura& asignatura
) const {

    Asignatura datos = asignatura;

    datos.idAsignatura =
        recortar(datos.idAsignatura);

    datos.nombre =
        recortar(datos.nombre);

    validarAsignatura(datos);

    return repo_.crearAsignatura(datos);
}


bool GestorAcademico::editarAsignatura(
    const Asignatura& asignatura
) const {

    Asignatura datos = asignatura;

    datos.idAsignatura =
        recortar(datos.idAsignatura);

    datos.nombre =
        recortar(datos.nombre);

    validarAsignatura(datos);

    return repo_.editarAsignatura(datos);
}


// ==================================================
// MALLAS CURRICULARES
// ==================================================

std::vector<MallaCurricular>
GestorAcademico::mallas(
    const std::string& idCarrera
) const {

    const std::string id =
        recortar(idCarrera);

    // El filtro de carrera es opcional.
    if (!id.empty()) {

        identificadorValido(
            id,
            "Identificador de carrera"
        );
    }

    return repo_.mallas(id);
}


std::optional<MallaCurricular>
GestorAcademico::obtenerMalla(
    const std::string& idMalla
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    return repo_.obtenerMalla(idMalla);
}


bool GestorAcademico::crearMalla(
    const MallaCurricular& malla
) const {

    MallaCurricular datos = malla;

    datos.nombre =
        recortar(datos.nombre);

    validarMalla(datos);

    // PostgreSQL genera el identificador.
    datos.idMalla.clear();

    // Toda malla nueva comienza activa.
    datos.estado = true;

    return repo_.crearMalla(datos);
}


// ==================================================
// TRAYECTORIA ACADEMICA ACTUAL
// ==================================================

std::optional<EstudianteMalla>
GestorAcademico::trayectoriaActual(
    const std::string& rutEstudiante
) const {

    const std::string rut =
        normalizarRut(rutEstudiante);

    return repo_.trayectoriaActual(rut);
}


// ==================================================
// HISTORIAL DE TRAYECTORIAS
// ==================================================

std::vector<EstudianteMalla>
GestorAcademico::historialTrayectoria(
    const std::string& rutEstudiante
) const {

    const std::string rut =
        normalizarRut(rutEstudiante);

    return repo_.historialTrayectoria(rut);
}


// ==================================================
// ASIGNAR MALLA CURRICULAR
// ==================================================

bool GestorAcademico::asignarMalla(
    const std::string& rutEstudiante,
    const std::string& idMalla,
    const std::string& fechaIngreso
) const {

    const std::string rut =
        normalizarRut(rutEstudiante);

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    const std::string fecha =
        recortar(fechaIngreso);

    if (!fechaISO(fecha)) {

        throw std::invalid_argument(
            "Fecha de ingreso invalida. "
            "Utilice YYYY-MM-DD"
        );
    }

    // El repositorio y PostgreSQL verifican
    // que el estudiante no posea otra
    // trayectoria abierta.

    return repo_.asignarMalla(
        rut,
        idMalla,
        fecha
    );
}


// ==================================================
// CAMBIAR ESTADO DE TRAYECTORIA
// ==================================================

bool GestorAcademico::cambiarEstadoTrayectoria(
    const std::string& idEstudianteMalla,
    const std::string& estado,
    const std::optional<std::string>& fechaTermino
) const {

    identificadorValido(
        idEstudianteMalla,
        "Identificador de trayectoria"
    );

    const std::string nuevoEstado =
        recortar(estado);

    if (
        !estadoAbierto(nuevoEstado) &&
        !estadoCerrado(nuevoEstado)
    ) {

        throw std::invalid_argument(
            "Estado de trayectoria invalido"
        );
    }

    std::optional<std::string> fecha;

    if (fechaTermino.has_value()) {

        const std::string valor =
            recortar(*fechaTermino);

        if (!valor.empty()) {

            if (!fechaISO(valor)) {

                throw std::invalid_argument(
                    "Fecha de termino invalida. "
                    "Utilice YYYY-MM-DD"
                );
            }

            fecha = valor;
        }
    }

    // Una trayectoria abierta no debe
    // tener fecha de termino.
    if (
        estadoAbierto(nuevoEstado) &&
        fecha.has_value()
    ) {

        throw std::invalid_argument(
            "Una trayectoria abierta no puede "
            "tener fecha de termino"
        );
    }

    // Una trayectoria cerrada requiere
    // una fecha de termino.
    if (
        estadoCerrado(nuevoEstado) &&
        !fecha.has_value()
    ) {

        throw std::invalid_argument(
            "Una trayectoria cerrada requiere "
            "una fecha de termino"
        );
    }

    // El repositorio verifica que la fecha
    // de termino no sea anterior al ingreso.

    return repo_.cambiarEstadoTrayectoria(
        idEstudianteMalla,
        nuevoEstado,
        fecha
    );
}