#pragma once

#include <string>


// ==================================================
// EXCEPCIONES AL ALCANCE DEL JEFE DE CARRERA
// ==================================================
//
// La regla base (ver AlcanceCarrera) limita al Jefe de Carrera
// a los estudiantes, mallas y cursos de sus carreras. Esta
// clase reune las tres excepciones a esa regla, para que se
// puedan revisar y ajustar en un solo lugar.
//
// Todas vienen activas por defecto: asi se comportaba AcademIA
// antes de existir esta clase. Para desactivar una, definir su
// variable con "false" en .env y reiniciar el servidor.
//
// Detalle de donde se aplica cada una y preguntas pendientes
// para el equipo: docs/ALCANCE_JEFE_CARRERA.md.

class PoliticaAlcanceCarrera {

public:

    // ALCANCE_JEFE_CURSOS_DICTADOS
    // Si la cuenta tambien tiene el rol Docente, conserva
    // los cursos que dicta personalmente (lectura y escritura),
    // aunque la asignatura no este en una malla de su carrera.
    bool cursosDictados = true;

    // ALCANCE_JEFE_CURSOS_CON_ALUMNOS
    // Puede consultar (no modificar) los cursos de otra
    // carrera en los que hay estudiantes de su carrera.
    bool cursosConAlumnosPropios = true;

    // ALCANCE_JEFE_ESTUDIANTES_SIN_MALLA
    // Puede ver a los estudiantes que todavia no tienen
    // ninguna malla, para poder asignarles una.
    bool estudiantesSinMalla = true;

    // Configuracion vigente, leida del entorno una sola vez.
    static const PoliticaAlcanceCarrera& vigente();

    static PoliticaAlcanceCarrera desdeEntorno();

    // Texto para el registro de inicio del servidor.
    std::string resumen() const;
};
