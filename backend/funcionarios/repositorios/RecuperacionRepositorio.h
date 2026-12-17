#pragma once

#include <string>

#include "repositorios/Repositorio.h"

// Tabla recuperacion_contrasena. Solo se guarda el hash de cada token, nunca el token.
class RecuperacionRepositorio : public Repositorio {
public:
    explicit RecuperacionRepositorio(BaseDatos db = BaseDatos()) : Repositorio(std::move(db)) {}

    bool solicitudReciente(const std::string& idUsuario, int segundos) const;
    // Anula los enlaces anteriores del usuario: solo sirve el último que se envió.
    void crear(const std::string& idUsuario, const std::string& tokenHash, int minutosVigencia) const;
    bool esVigente(const std::string& tokenHash) const;
    // Cambia la contraseña y gasta el token. Lanza EnlaceInvalido o CuentaInhabilitada.
    void consumir(const std::string& tokenHash, const std::string& contrasenaEncriptada) const;

private:
    static std::string condicionVigente(const std::string& alias = "");
};
