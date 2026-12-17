#include "predictivo/RepositorioPredictivo.hpp"

#include "config/Entorno.h"
#include "db/BaseDatos.h"

#include <iostream>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>


int main() {

    try {

        Entorno::cargar();

        RepositorioPredictivo repositorio;


        // ==========================================
        // PRUEBA 1: RECUPERAR INSCRIPCION
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 1: RECUPERAR INSCRIPCION\n"
            << "==========================================\n";

        const auto resultado =
            repositorio.obtenerDatos("1");

        if (!resultado.has_value()) {

            throw std::runtime_error(
                "No se encontro la inscripcion de prueba."
            );

        }

        const DatosPredictivos& datos =
            resultado.value();

        if (datos.idInscripcion != "1") {

            throw std::runtime_error(
                "El identificador recuperado no coincide."
            );

        }

        std::cout
            << "Inscripcion: "
            << datos.idInscripcion
            << "\n";

        std::cout
            << "Curso: "
            << datos.idCurso
            << "\n";

        std::cout
            << "Asignatura: "
            << datos.nombreAsignatura
            << "\n";

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 2: CONTEXTO ACADEMICO
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 2: CONTEXTO ACADEMICO\n"
            << "==========================================\n";

        std::cout
            << "Curso activo: "
            << (datos.cursoActivo ? "Si" : "No")
            << "\n";

        std::cout
            << "Resultado academico: "
            << datos.resultadoAcademico.value_or(
                "Pendiente"
            )
            << "\n";

        std::cout
            << "Inicio del periodo: "
            << datos.fechaInicioPeriodo
            << "\n";

        std::cout
            << "Fecha de inscripcion: "
            << datos.fechaInscripcion
            << "\n";

        std::cout
            << "Fecha de corte: "
            << datos.fechaCorte
            << "\n";

        std::cout
            << "Dias transcurridos: "
            << datos.diasTranscurridos
            << "\n";

        if (
            datos.idCurso != "1" ||
            datos.cursoActivo ||
            datos.resultadoAcademico.value_or("") !=
                "Aprobado" ||
            datos.fechaInicioPeriodo != "2026-03-02" ||
            datos.fechaInscripcion != "2026-03-02" ||
            datos.fechaCorte != "2026-05-01" ||
            datos.fechaRetiro.has_value() ||
            datos.diasTranscurridos < 60
        ) {

            throw std::runtime_error(
                "El contexto academico no coincide "
                "con los datos de prueba esperados."
            );

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 3: VARIABLES PREDICTIVAS
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 3: VARIABLES PREDICTIVAS\n"
            << "==========================================\n";

        std::cout
            << datos.variablesJson().dump(4)
            << "\n";

        if (
            !datos.promedioDia60.has_value() ||

            std::abs(
                datos.promedioDia60.value() - 3.5
            ) > 0.000001 ||

            datos.evaluacionesEntregadas != 2 ||

            datos.calificacionesConocidas != 2 ||

            datos.calificacionesDesconocidas != 0 ||

            std::abs(
                datos.ponderacionEntregada - 60.0
            ) > 0.000001 ||

            datos.intentosPrevios != 0
        ) {

            throw std::runtime_error(
                "Las variables predictivas no coinciden "
                "con los valores esperados."
            );

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 4: CONVERSION A JSON
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 4: CONVERSION A JSON\n"
            << "==========================================\n";

        const auto variables =
            datos.variablesJson();

        const nlohmann::json esperado = {

            {"promedio_dia_60", 3.5},

            {"evaluaciones_entregadas", 2},

            {"calificaciones_conocidas", 2},

            {"calificaciones_desconocidas", 0},

            {"ponderacion_entregada", 60.0},

            {"num_of_prev_attempts", 0}

        };

        if (
            !variables.is_object() ||
            variables.size() != 6 ||
            variables != esperado
        ) {

            throw std::runtime_error(
                "El JSON predictivo no posee "
                "la estructura esperada."
            );

        }

        if (
            variables.contains("rut_estudiante") ||
            variables.contains("rut_docente") ||
            variables.contains("id_inscripcion") ||
            variables.contains("id_curso") ||
            variables.contains("resultado_academico")
        ) {

            throw std::runtime_error(
                "El JSON contiene informacion "
                "academica no autorizada para FastAPI."
            );

        }

        std::cout
            << "Cantidad de variables: "
            << variables.size()
            << "\n";

        std::cout
            << "JSON sin identificadores personales.\n";

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 5: INSCRIPCION INEXISTENTE
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 5: INSCRIPCION INEXISTENTE\n"
            << "==========================================\n";

        const auto inexistente =
            repositorio.obtenerDatos("2147483647");

        if (inexistente.has_value()) {

            throw std::runtime_error(
                "El identificador de prueba existe. "
                "Debe seleccionarse otro identificador."
            );

        }

        std::cout
            << "No se encontraron registros.\n";

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // PRUEBA 6: IDENTIFICADORES INVALIDOS
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "PRUEBA 6: IDENTIFICADORES INVALIDOS\n"
            << "==========================================\n";

        const std::vector<std::string>
            identificadoresInvalidos = {

                "",
                "0",
                "-1",
                "abc",
                "1.5",
                "2147483648",
                "1 OR 1=1"

            };

        for (
            const auto& identificador :
            identificadoresInvalidos
        ) {

            bool rechazado = false;

            try {

                repositorio.obtenerDatos(
                    identificador
                );

            } catch (
                const std::invalid_argument&
            ) {

                rechazado = true;

            }

            if (!rechazado) {

                throw std::runtime_error(
                    "Se acepto un identificador invalido."
                );

            }

            std::cout
                << "Identificador rechazado: ["
                << identificador
                << "]\n";

        }

        std::cout << "PRUEBA SUPERADA\n";


        // ==========================================
        // RESULTADO FINAL
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "TODAS LAS PRUEBAS FUERON SUPERADAS\n"
            << "==========================================\n";

        return 0;

    } catch (const std::exception& error) {

        std::cerr
            << "\nERROR EN LA PRUEBA: "
            << error.what()
            << "\n";

        return 1;

    }

}