
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

#include "dominio/Excepciones.h"
#include "modelos/Usuario.h"
#include "repositorios/Repositorio.h"

class UsuarioRepositorio : public Repositorio {

public:

    struct CuentaCreada {

        std::string idUsuario;
        std::string nombreUsuario;
    };

    explicit UsuarioRepositorio(
        BaseDatos db = BaseDatos()
    ) : Repositorio(std::move(db)) {}

    virtual std::optional<Usuario> buscarPorId(
        const std::string& idUsuario
    ) const;

    std::optional<Usuario> buscarPorCorreoInstitucional(
        const std::string& correo
    ) const;

    std::optional<Usuario> buscarPorNombreUsuario(
        const std::string& nombreUsuario
    ) const;

    virtual std::optional<Usuario> buscarPorCredencial(
        const std::string& identificador
    ) const;

    virtual std::vector<Usuario> listar() const;

    virtual nlohmann::json resumenUsuarios() const;

    virtual long long contarAdminsActivos(
        const std::optional<std::string>& excluirId =
            std::nullopt
    ) const;

    // Crear una cuenta y devolver los datos generados.
    virtual CuentaCreada crear(
        const Usuario& usuario
    ) const;

    virtual void actualizar(
        const Usuario& usuario
    ) const;

    virtual bool guardarEstado(
        const Usuario& usuario
    ) const;

    virtual bool guardarContrasena(
        const Usuario& usuario
    ) const;

    virtual bool eliminar(
        const std::string& idUsuario
    ) const;

private:

    std::optional<Usuario> buscar(
        const std::string& condicion,
        const std::string& valor
    ) const;

    static Usuario usuarioDesdeFila(
        const pqxx::row_ref& fila
    );

    static std::shared_ptr<Persona> titularDesdeFila(
        const pqxx::row_ref& fila
    );

    static void cargarRoles(
        pqxx::work& transaccion,
        Usuario& usuario
    );

    static void insertarRoles(
        pqxx::work& transaccion,
        const Usuario& usuario
    );

    // Comprobar disponibilidad del nombre de usuario.
    static bool nombreUsuarioDisponible(
        pqxx::work& transaccion,
        const std::string& nombreUsuario
    );

    // Seleccionar automaticamente un nombre disponible.
    static std::string generarNombreUsuario(
        pqxx::work& transaccion,
        const Persona& titular
    );

    static UsuarioDuplicado duplicado(
        const pqxx::unique_violation& error
    );
};
