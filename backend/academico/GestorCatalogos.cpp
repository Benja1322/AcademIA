#include "GestorCatalogos.hpp"
#include "../util/ValidadorRut.hpp"

#include <stdexcept>
#include <string>
#include <cstddef>
#include <charconv>
#include <system_error>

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


    // Contar caracteres considerando texto UTF-8.
    std::size_t longitudTexto(const std::string& texto) {

        std::size_t longitud = 0;

        for (unsigned char caracter : texto) {

            if ((caracter & 0xC0) != 0x80) {
                ++longitud;
            }
        }

        return longitud;
    }


    // Validar campos de texto obligatorios.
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


    // Validar identificadores INTEGER de PostgreSQL.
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


    // Validar valores numericos.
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


    // Validar codigo institucional de una asignatura.
    void asignaturaValida(
        const std::string& idAsignatura
    ) {

        requerido(
            idAsignatura,
            30,
            "Identificador de asignatura"
        );
    }


    // Validar semestre.
    void semestreValido(int numeroSemestre) {

        enteroValido(
            numeroSemestre,
            1,
            32767,
            "Numero de semestre"
        );
    }


    // Validar tipo de ramo.
    void tipoRamoValido(
        const std::string& tipoRamo
    ) {

        requerido(
            tipoRamo,
            30,
            "Tipo de ramo"
        );
    }

}


// ==================================================
// FACULTADES
// ==================================================

std::vector<FacultadAcademica>
GestorCatalogos::facultades() const {

    return repo_.facultades();
}


bool GestorCatalogos::crearFacultad(
    const FacultadAcademica& facultad
) const {

    FacultadAcademica datos = facultad;

    datos.nombre = recortar(datos.nombre);

    requerido(
        datos.nombre,
        150,
        "Nombre de facultad"
    );

    // El identificador es generado por PostgreSQL.
    datos.id.clear();

    // Toda facultad nueva comienza activa.
    datos.estado = true;

    return repo_.crearFacultad(datos);
}


bool GestorCatalogos::editarFacultad(
    const FacultadAcademica& facultad
) const {

    FacultadAcademica datos = facultad;

    datos.nombre = recortar(datos.nombre);

    identificadorValido(
        datos.id,
        "Identificador de facultad"
    );

    requerido(
        datos.nombre,
        150,
        "Nombre de facultad"
    );

    return repo_.editarFacultad(datos);
}


bool GestorCatalogos::cambiarEstadoFacultad(
    const std::string& id,
    bool estado
) const {

    identificadorValido(
        id,
        "Identificador de facultad"
    );

    return repo_.cambiarEstadoFacultad(
        id,
        estado
    );
}


// ==================================================
// CARRERAS
// ==================================================

std::vector<CarreraAcademica>
GestorCatalogos::carreras() const {

    return repo_.carreras();
}


bool GestorCatalogos::crearCarrera(
    const CarreraAcademica& carrera
) const {

    CarreraAcademica datos = carrera;

    datos.nombre = recortar(datos.nombre);

    requerido(
        datos.nombre,
        150,
        "Nombre de carrera"
    );

    identificadorValido(
        datos.idFacultad,
        "Identificador de facultad"
    );

    // El identificador es generado por PostgreSQL.
    datos.id.clear();

    // Toda carrera nueva comienza activa.
    datos.estado = true;

    return repo_.crearCarrera(datos);
}


bool GestorCatalogos::editarCarrera(
    const CarreraAcademica& carrera
) const {

    CarreraAcademica datos = carrera;

    datos.nombre = recortar(datos.nombre);

    identificadorValido(
        datos.id,
        "Identificador de carrera"
    );

    requerido(
        datos.nombre,
        150,
        "Nombre de carrera"
    );

    identificadorValido(
        datos.idFacultad,
        "Identificador de facultad"
    );

    return repo_.editarCarrera(datos);
}


bool GestorCatalogos::cambiarEstadoCarrera(
    const std::string& id,
    bool estado
) const {

    identificadorValido(
        id,
        "Identificador de carrera"
    );

    return repo_.cambiarEstadoCarrera(
        id,
        estado
    );
}


// ==================================================
// MALLAS CURRICULARES
// ==================================================

bool GestorCatalogos::actualizarMalla(
    const std::string& idMalla,
    const std::string& nombre,
    int anioVigencia,
    int cantidadSemestres,
    bool estado
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    const std::string nombreLimpio =
        recortar(nombre);

    requerido(
        nombreLimpio,
        150,
        "Nombre de malla curricular"
    );

    enteroValido(
        anioVigencia,
        1900,
        2200,
        "Anio de vigencia"
    );

    enteroValido(
        cantidadSemestres,
        1,
        32767,
        "Cantidad de semestres"
    );

    return repo_.actualizarMalla(
        idMalla,
        nombreLimpio,
        anioVigencia,
        cantidadSemestres,
        estado
    );
}


// ==================================================
// RAMOS DE LA MALLA CURRICULAR
// ==================================================

std::vector<RamoMalla>
GestorCatalogos::ramosMalla(
    const std::string& idMalla
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    return repo_.ramosMalla(idMalla);
}


bool GestorCatalogos::asociarAsignatura(
    const std::string& idMalla,
    const std::string& idAsignatura,
    int numeroSemestre,
    const std::string& tipoRamo
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    const std::string asignatura =
        recortar(idAsignatura);

    const std::string tipo =
        recortar(tipoRamo);

    asignaturaValida(asignatura);

    semestreValido(numeroSemestre);

    tipoRamoValido(tipo);

    return repo_.asociarAsignatura(
        idMalla,
        asignatura,
        numeroSemestre,
        tipo
    );
}


bool GestorCatalogos::editarRamoMalla(
    const std::string& idMalla,
    const std::string& idRamo,
    int numeroSemestre,
    const std::string& tipoRamo
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    identificadorValido(
        idRamo,
        "Identificador de ramo"
    );

    semestreValido(numeroSemestre);

    const std::string tipo =
        recortar(tipoRamo);

    tipoRamoValido(tipo);

    return repo_.editarRamoMalla(
        idMalla,
        idRamo,
        numeroSemestre,
        tipo
    );
}


bool GestorCatalogos::quitarAsignatura(
    const std::string& idMalla,
    const std::string& idRamo
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    identificadorValido(
        idRamo,
        "Identificador de ramo"
    );

    return repo_.quitarAsignatura(
        idMalla,
        idRamo
    );
}


// ==================================================
// PRERREQUISITOS
// ==================================================

std::vector<PrerrequisitoMalla>
GestorCatalogos::prerrequisitos(
    const std::string& idMalla
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    return repo_.prerrequisitos(idMalla);
}


bool GestorCatalogos::crearPrerrequisito(
    const std::string& idMalla,
    const std::string& idRamo,
    const std::string& idRamoRequerido
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    identificadorValido(
        idRamo,
        "Identificador de ramo"
    );

    identificadorValido(
        idRamoRequerido,
        "Identificador de ramo requerido"
    );

    if (idRamo == idRamoRequerido) {

        throw std::invalid_argument(
            "Un ramo no puede ser prerrequisito de si mismo"
        );
    }

    return repo_.crearPrerrequisito(
        idMalla,
        idRamo,
        idRamoRequerido
    );
}


bool GestorCatalogos::eliminarPrerrequisito(
    const std::string& idMalla,
    const std::string& idRamo,
    const std::string& idRamoRequerido
) const {

    identificadorValido(
        idMalla,
        "Identificador de malla"
    );

    identificadorValido(
        idRamo,
        "Identificador de ramo"
    );

    identificadorValido(
        idRamoRequerido,
        "Identificador de ramo requerido"
    );

    return repo_.eliminarPrerrequisito(
        idMalla,
        idRamo,
        idRamoRequerido
    );
}


// ==================================================
// CREDITOS DE ASIGNATURAS
// ==================================================

bool GestorCatalogos::definirCreditos(
    const std::string& idAsignatura,
    int creditos
) const {

    const std::string asignatura =
        recortar(idAsignatura);

    asignaturaValida(asignatura);

    enteroValido(
        creditos,
        1,
        32767,
        "Cantidad de creditos"
    );

    return repo_.definirCreditos(
        asignatura,
        creditos
    );
}


// ==================================================
// FICHA ACADEMICA
// ==================================================

std::optional<FichaAcademica>
GestorCatalogos::ficha(
    const std::string& rut
) const {

    const std::string rutNormalizado =
        ValidadorRut::normalizar(recortar(rut));

    if (!ValidadorRut::validar(rutNormalizado)) {

        throw std::invalid_argument(
            "RUT invalido"
        );
    }

    return repo_.ficha(rutNormalizado);
}