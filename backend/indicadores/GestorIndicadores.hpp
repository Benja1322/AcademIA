#pragma once

#include "indicadores/RepositorioIndicadores.hpp"
#include "seguridad_academica/AlcanceCarrera.hpp"

#include <nlohmann/json.hpp>


// Indicadores de los paneles de administracion y jefatura.
class GestorIndicadores {

public:

    // El alcance ya debe estar autorizado por el controlador.
    nlohmann::json consultar(
        const AlcanceCarrera& alcance
    ) const;

private:

    RepositorioIndicadores repositorio_;
};
