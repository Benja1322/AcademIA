#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>


// ==================================================
// MODELOS DE LA SIMULACION CURRICULAR
// ==================================================

// Situacion de un ramo segun las inscripciones registradas.
enum class SituacionRamo {
    APROBADO,
    EN_CURSO,
    PENDIENTE
};


struct RamoSimulado {

    int idRamo = 0;
    std::string idAsignatura;
    std::string nombre;
    int creditos = 0;
    int numeroSemestre = 0;
    std::string tipoRamo;

    SituacionRamo situacion = SituacionRamo::PENDIENTE;

    // Veces que el estudiante lo ha reprobado.
    int reprobaciones = 0;

    // Identificadores de los ramos requeridos.
    std::vector<int> requisitos;
};


// Estado de un estudiante frente a su malla. No contiene
// el RUT ni el nombre del estudiante.
struct ContextoSimulacion {

    int idMalla = 0;
    std::string nombreMalla;
    std::string nombreCarrera;
    int cantidadSemestres = 0;
    std::string estadoTrayectoria;

    // Ordenados por semestre de la malla.
    std::vector<RamoSimulado> ramos;
};


// Cursos registrados para el periodo siguiente al actual.
struct OfertaPeriodo {

    int idPeriodo = 0;
    std::string fechaInicio;
    int semestre = 0;

    // Cursos abiertos del periodo, de cualquier asignatura.
    int cursosRegistrados = 0;

    // Asignaturas de la malla del estudiante con al menos
    // un curso abierto en el periodo.
    std::set<std::string> asignaturas;
};


// Condiciones con las que se proyecta un escenario.
struct ParametrosEscenario {

    ContextoSimulacion contexto;
    int maxCreditos = 0;
};


// Ramos que se dictan en el primer semestre proyectado.
// std::nullopt: se supone que se dictan todos.
using OfertaPrimerSemestre = std::optional<std::set<int>>;


struct SemestreProyectado {

    // 1 es el semestre siguiente al actual.
    int semestre = 0;
    int creditos = 0;
    std::vector<int> ramos;
};


struct RamoBloqueado {

    int idRamo = 0;
    std::string motivo;
};


struct ProyeccionCurricular {

    std::vector<SemestreProyectado> plan;
    std::vector<RamoBloqueado> bloqueados;

    // Ramos que se podian cursar en el primer semestre, pero
    // no tienen curso en la oferta registrada del periodo.
    std::vector<int> postergadosPorOferta;

    bool completa() const { return bloqueados.empty(); }
};
