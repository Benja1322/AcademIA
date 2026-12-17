#pragma once

#include <memory>
#include <optional>
#include <string>

#include "modelos/Entidad.h"

class Persona : public ConEstado {
public:
    struct Datos {
        std::string rut;
        std::string idUsuario;
        std::string nombres;
        std::string apellidoPaterno;
        std::optional<std::string> apellidoMaterno;
        std::optional<std::string> fechaNacimiento;
        std::optional<std::string> correoInstitucional;
        std::optional<std::string> correoPersonal;
        std::optional<std::string> telefono;
        std::string estado = ACTIVO;
    };

    explicit Persona(Datos datos) : ConEstado(datos.estado), datos_(std::move(datos)) {}

    // También es el nombre de la tabla donde se guarda la ficha.
    virtual std::string tipo() const = 0;
    virtual bool admiteRol(const std::string& nombreRol) const = 0;

    static std::shared_ptr<Persona> crearParaRol(const std::string& nombreRol, Datos datos);
    // nullptr si el tipo no es conocido.
    static std::shared_ptr<Persona> crearDeTipo(const std::string& tipo, Datos datos,
                                                std::optional<std::string> fechaIngreso = std::nullopt);

    const std::string& rut() const { return datos_.rut; }
    const std::string& idUsuario() const { return datos_.idUsuario; }
    const std::string& nombres() const { return datos_.nombres; }
    const std::string& apellidoPaterno() const { return datos_.apellidoPaterno; }
    const std::optional<std::string>& apellidoMaterno() const { return datos_.apellidoMaterno; }
    const std::optional<std::string>& fechaNacimiento() const { return datos_.fechaNacimiento; }
    const std::optional<std::string>& correoInstitucional() const { return datos_.correoInstitucional; }
    const std::optional<std::string>& correoPersonal() const { return datos_.correoPersonal; }
    const std::optional<std::string>& telefono() const { return datos_.telefono; }

    std::string obtenerNombreCompleto() const;
    void actualizarDatos(const std::string& nombres, const std::string& apellidoPaterno,
                         const std::string& apellidoMaterno, const std::string& correo);

protected:
    Datos datos_;
};
