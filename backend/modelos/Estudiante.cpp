#include "Estudiante.hpp"

Estudiante::Estudiante(
    const DatosEstudiante& datos
) : datos(datos) {
}

std::string Estudiante::obtenerRut() const {
    return datos.rut;
}

std::string Estudiante::obtenerNombreCompleto() const {

    std::string nombreCompleto =
        datos.nombres + " " + datos.apellidoPaterno;

    if (
        datos.apellidoMaterno.has_value() &&
        !datos.apellidoMaterno->empty()
    ) {
        nombreCompleto += " " + datos.apellidoMaterno.value();
    }

    return nombreCompleto;
}

bool Estudiante::obtenerEstado() const {
    return datos.estado;
}

DatosEstudiante Estudiante::obtenerDatos() const {
    return datos;
}

void Estudiante::actualizarDatos(
    const DatosEstudiante& nuevosDatos
) {
    DatosEstudiante actualizados = nuevosDatos;

    // El RUT no puede modificarse.
    actualizados.rut = datos.rut;

    // El estado se modifica mediante su propio metodo.
    actualizados.estado = datos.estado;

    // La informacion academica no se modifica
    // mediante la actualizacion de datos personales.
    actualizados.idCarrera = datos.idCarrera;
    actualizados.nombreCarrera = datos.nombreCarrera;

    datos = actualizados;
}

void Estudiante::establecerEstado(
    bool nuevoEstado
) {
    datos.estado = nuevoEstado;
}