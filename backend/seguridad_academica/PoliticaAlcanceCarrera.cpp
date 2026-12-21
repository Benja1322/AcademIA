#include "seguridad_academica/PoliticaAlcanceCarrera.hpp"

#include "config/Entorno.h"

#include <algorithm>
#include <cctype>


namespace {

// Solo "false", "0" o "no" desactivan: un valor mal escrito
// conserva el comportamiento original.
bool activa(const std::string& clave) {

    std::string valor = Entorno::obtener(clave, "true");

    std::transform(
        valor.begin(),
        valor.end(),
        valor.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return !(valor == "false" || valor == "0" || valor == "no");
}

std::string estado(bool valor) {
    return valor ? "si" : "no";
}

}


PoliticaAlcanceCarrera PoliticaAlcanceCarrera::desdeEntorno() {

    PoliticaAlcanceCarrera politica;

    politica.cursosDictados =
        activa("ALCANCE_JEFE_CURSOS_DICTADOS");

    politica.cursosConAlumnosPropios =
        activa("ALCANCE_JEFE_CURSOS_CON_ALUMNOS");

    politica.estudiantesSinMalla =
        activa("ALCANCE_JEFE_ESTUDIANTES_SIN_MALLA");

    return politica;
}


const PoliticaAlcanceCarrera& PoliticaAlcanceCarrera::vigente() {

    // Se lee la primera vez que se usa, despues de Entorno::cargar().
    static const PoliticaAlcanceCarrera politica = desdeEntorno();

    return politica;
}


std::string PoliticaAlcanceCarrera::resumen() const {

    return
        "Excepciones del Jefe de Carrera: cursos que dicta = " +
        estado(cursosDictados) +
        ", cursos con alumnos propios (lectura) = " +
        estado(cursosConAlumnosPropios) +
        ", estudiantes sin malla = " +
        estado(estudiantesSinMalla) + ".";
}
