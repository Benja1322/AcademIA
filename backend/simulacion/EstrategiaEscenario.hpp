#pragma once

#include "simulacion/ModelosSimulacion.hpp"

#include <memory>
#include <string>
#include <vector>


// ==================================================
// ESCENARIOS DE PROGRESION (ESTRATEGIA)
// ==================================================
//
// Cada escenario transforma el estado real del estudiante en
// las condiciones de la proyeccion. Para agregar uno nuevo,
// crear otra clase derivada y registrarla en
// CatalogoEscenarios::todos(); el motor, el controlador y la
// interfaz no cambian.

class EstrategiaEscenario {

public:

    virtual ~EstrategiaEscenario() = default;

    // Identificador estable que usa la API.
    virtual std::string tipo() const = 0;

    virtual std::string nombre() const = 0;

    virtual std::string descripcion() const = 0;

    virtual ParametrosEscenario preparar(
        const ContextoSimulacion& contexto,
        int maxCreditos
    ) const = 0;
};


// Se aprueba todo lo que esta en curso.
class EscenarioOptimista : public EstrategiaEscenario {

public:

    std::string tipo() const override;
    std::string nombre() const override;
    std::string descripcion() const override;

    ParametrosEscenario preparar(
        const ContextoSimulacion& contexto,
        int maxCreditos
    ) const override;
};


// Se reprueba todo lo que esta en curso.
class EscenarioEnCursoReprobado : public EstrategiaEscenario {

public:

    std::string tipo() const override;
    std::string nombre() const override;
    std::string descripcion() const override;

    ParametrosEscenario preparar(
        const ContextoSimulacion& contexto,
        int maxCreditos
    ) const override;
};


// Se aprueba lo que esta en curso, pero se toma
// la mitad de la carga academica.
class EscenarioCargaReducida : public EstrategiaEscenario {

public:

    std::string tipo() const override;
    std::string nombre() const override;
    std::string descripcion() const override;

    ParametrosEscenario preparar(
        const ContextoSimulacion& contexto,
        int maxCreditos
    ) const override;
};


class CatalogoEscenarios {

public:

    static std::vector<std::unique_ptr<EstrategiaEscenario>>
    todos();
};
