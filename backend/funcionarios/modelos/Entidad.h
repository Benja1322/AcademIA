#pragma once

#include <string>
#include <utility>

inline const std::string ACTIVO = "Activo";
inline const std::string INACTIVO = "Inactivo";

class Entidad {
public:
    virtual ~Entidad() = default;
};

class ConEstado : public Entidad {
public:
    explicit ConEstado(std::string estado = ACTIVO) : estado_(std::move(estado)) {}

    const std::string& estado() const { return estado_; }

    // Un estado NULL en la BD cuenta como activo.
    bool estaActivo() const { return (estado_.empty() ? ACTIVO : estado_) == ACTIVO; }

protected:
    std::string estado_;
};
