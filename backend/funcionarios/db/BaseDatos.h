#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>
#include <pqxx/pqxx>

// Conexión a PostgreSQL con DB_HOST, DB_PORT, DB_NAME, DB_USER y DB_PASSWORD.
class BaseDatos {
public:
    BaseDatos();

    // Cada operación abre su propia conexión.
    pqxx::connection conectar() const;
    bool probarConexion() const;

    // Sirven tanto para pqxx::field como para pqxx::field_ref.
    template <class Campo>
    static std::optional<std::string> textoOpcional(const Campo& campo) {
        if (campo.is_null()) return std::nullopt;
        return std::string(campo.view());
    }
    template <class Campo>
    static std::string texto(const Campo& campo) {
        return campo.is_null() ? std::string() : std::string(campo.view());
    }
    template <class Fila>
    static nlohmann::json filaAJson(const Fila& fila) {
        nlohmann::json objeto = nlohmann::json::object();
        for (std::size_t i = 0; i < static_cast<std::size_t>(fila.size()); ++i) {
            const auto campo = fila[static_cast<pqxx::row::size_type>(i)];
            objeto[campo.name()] = campoAJson(campo.is_null(), campo.type(), campo.view());
        }
        return objeto;
    }
    static nlohmann::json resultadoAJson(const pqxx::result& resultado);

private:
    static nlohmann::json campoAJson(bool esNulo, pqxx::oid tipo, std::string_view valor);

    std::string cadenaConexion_;
};
