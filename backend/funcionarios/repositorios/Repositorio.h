#pragma once

#include <utility>

#include "db/BaseDatos.h"

class Repositorio {
public:
    virtual ~Repositorio() = default;

protected:
    explicit Repositorio(BaseDatos db) : db_(std::move(db)) {}

    BaseDatos db_;
};
