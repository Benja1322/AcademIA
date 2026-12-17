#pragma once

#include <string>
#include <utility>
#include <nlohmann/json.hpp>

#include "repositorios/Repositorio.h"

struct DatosFichaFuncionario {

    std::string rut;
    std::string nombres;
    std::string apellidoPaterno;
    std::string apellidoMaterno;
    std::string correoInstitucional;

};

class FuncionarioRepositorio : public Repositorio {

public:

    explicit FuncionarioRepositorio(
        BaseDatos db = BaseDatos()
    ) : Repositorio(std::move(db)) {}

    // ==========================================
    // GESTION DE FUNCIONARIOS
    // ==========================================

    nlohmann::json listar() const;

    nlohmann::json obtener(
        const std::string& rut
    ) const;

    void registrar(
        const DatosFichaFuncionario& datos
    ) const;

    void actualizar(
        const DatosFichaFuncionario& datos
    ) const;

    void cambiarEstado(
        const std::string& rut,
        bool estado
    ) const;

    // ==========================================
    // ASOCIACIONES INSTITUCIONALES
    // ==========================================

    nlohmann::json listarAsociaciones(
        const std::string& rut
    ) const;

    void asociarCarrera(
        const std::string& rut,
        int idCarrera,
        const std::string& cargo
    ) const;

    void eliminarAsociacion(
        const std::string& rut,
        int idCarrera,
        const std::string& cargo
    ) const;

};