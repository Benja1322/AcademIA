#pragma once

#include <string>

#include "db/BaseDatos.h"

// Se aplica en cada arranque y se puede repetir sin problemas: crea lo que falte y migra
// las bases creadas con el esquema anterior. La única migración que borra columnas copia
// antes los nombres de `usuario` a `funcionario`/`estudiante`, en la misma transacción.
class Esquema {
public:
    explicit Esquema(BaseDatos db = BaseDatos()) : db_(std::move(db)) {}

    void aplicarMigraciones() const;

private:
    // Cada paso va en su propia transacción: si uno falla se informa y el resto se aplica igual.
    void ejecutar(const std::string& sql) const;
    void sembrarRoles() const;
    // Los roles por defecto se asignan solo cuando el permiso se inserta por primera vez,
    // para no pisar los cambios que se hagan después en rol_permiso.
    void sembrarPermisos() const;
    void sembrarAdminInicial() const;

    BaseDatos db_;
};
