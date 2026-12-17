#pragma once

#include <string>
#include <optional>

struct DatosEstudiante {
    std::string rut;
    std::string nombres;
    std::string apellidoPaterno;
    std::optional<std::string> apellidoMaterno;
    std::string fechaNacimiento;
    std::optional<std::string> genero;
    std::string correoInstitucional;
    std::optional<std::string> telefono;
    bool estado = true;

    // Información académica obtenida mediante consultas.
    std::optional<std::string> idCarrera;
    std::optional<std::string> nombreCarrera;
};

class Estudiante {
private:
    DatosEstudiante datos;

public:
    explicit Estudiante(const DatosEstudiante& datos);

    std::string obtenerRut() const;

    std::string obtenerNombreCompleto() const;

    bool obtenerEstado() const;

    DatosEstudiante obtenerDatos() const;

    void actualizarDatos(
        const DatosEstudiante& nuevosDatos
    );

    void establecerEstado(bool nuevoEstado);
};