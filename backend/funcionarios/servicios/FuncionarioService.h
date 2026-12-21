#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "modelos/Usuario.h"
#include "repositorios/FuncionarioRepositorio.h"
#include "repositorios/UsuarioRepositorio.h"

struct DatosFuncionarioNuevo {
    std::string rut;
    std::string nombres;
    std::string apellidoPaterno;
    std::string apellidoMaterno;
    std::optional<std::string> fechaNacimiento;
    std::string correoInstitucional;
    std::optional<std::string> correoPersonal;
    std::optional<std::string> telefono;
    std::optional<std::string> fechaIngreso;
    std::string contrasena;
    int idRol = 0;
};

class FuncionarioService {
public:
    // "carreras" limita el listado (ver AlcanceCarrera).
    nlohmann::json listar(
        const std::optional<std::string>& carreras = std::nullopt
    ) const;
    // Crea la cuenta con contraseña provisional y la ficha de funcionario.
    void registrar(const DatosFuncionarioNuevo& datos, const Usuario& actor) const;

private:
    FuncionarioRepositorio funcionarios_;
    UsuarioRepositorio usuarios_;
};
