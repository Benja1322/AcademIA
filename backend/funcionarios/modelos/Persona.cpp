#include "modelos/Persona.h"

#include "modelos/EstudianteCuenta.h"
#include "modelos/Funcionario.h"
#include "util/Texto.h"

std::shared_ptr<Persona> Persona::crearParaRol(const std::string& nombreRol, Datos datos) {
    if (EstudianteCuenta::admite(nombreRol)) return std::make_shared<EstudianteCuenta>(std::move(datos));
    return std::make_shared<Funcionario>(std::move(datos));
}

std::shared_ptr<Persona> Persona::crearDeTipo(const std::string& tipo, Datos datos,
                                              std::optional<std::string> fechaIngreso) {
    if (tipo == Funcionario::TIPO) return std::make_shared<Funcionario>(std::move(datos), std::move(fechaIngreso));
    if (tipo == EstudianteCuenta::TIPO) return std::make_shared<EstudianteCuenta>(std::move(datos));
    return nullptr;
}

std::string Persona::obtenerNombreCompleto() const {
    std::vector<std::string> partes;
    for (const auto& parte : {datos_.nombres, datos_.apellidoPaterno, datos_.apellidoMaterno.value_or("")})
        if (!parte.empty()) partes.push_back(parte);
    return Texto::unir(partes, " ");
}

void Persona::actualizarDatos(const std::string& nombres, const std::string& apellidoPaterno,
                              const std::string& apellidoMaterno, const std::string& correo) {
    datos_.nombres = nombres;
    datos_.apellidoPaterno = apellidoPaterno;
    datos_.apellidoMaterno = apellidoMaterno.empty() ? std::nullopt : std::optional<std::string>(apellidoMaterno);
    datos_.correoInstitucional = correo;
}
