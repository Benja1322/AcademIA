#include "predictivo/RepositorioPredictivo.hpp"
#include "config/Entorno.h"

#include <iostream>
#include <string>
#include <stdexcept>


int main(int argc, char* argv[]) {

    try {

        // ==========================================
        // VALIDAR ARGUMENTOS
        // ==========================================

        if (argc != 2) {

            std::cerr
                << "Uso: prueba_casos_predictivos.exe "
                << "<id_inscripcion>\n";

            return 1;

        }


        // ==========================================
        // CARGAR CONFIGURACION
        // ==========================================

        Entorno::cargar();

        const std::string idInscripcion =
            argv[1];

        RepositorioPredictivo repositorio;


        // ==========================================
        // RECUPERAR DATOS PREDICTIVOS
        // ==========================================

        const auto resultado =
            repositorio.obtenerDatos(
                idInscripcion
            );

        if (!resultado.has_value()) {

            throw std::runtime_error(
                "La inscripcion solicitada no existe."
            );

        }

        const DatosPredictivos& datos =
            resultado.value();


        // ==========================================
        // MOSTRAR CONTEXTO ACADEMICO
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "CONTEXTO ACADEMICO\n"
            << "==========================================\n";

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
            << "Fecha de retiro: "
            << datos.fechaRetiro.value_or(
                "Sin retiro"
            )
            << "\n";

        std::cout
            << "Fecha de corte: "
            << datos.fechaCorte
            << "\n";

        std::cout
            << "Dias transcurridos: "
            << datos.diasTranscurridos
            << "\n";


        // ==========================================
        // MOSTRAR VARIABLES PREDICTIVAS
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "VARIABLES PREDICTIVAS\n"
            << "==========================================\n";

        const auto variables =
            datos.variablesJson();

        std::cout
            << variables.dump(4)
            << "\n";


        // ==========================================
        // VERIFICAR ESTRUCTURA JSON
        // ==========================================

        if (
            !variables.is_object() ||
            variables.size() != 6
        ) {

            throw std::runtime_error(
                "La estructura JSON no es valida."
            );

        }

        std::cout
            << "\n==========================================\n"
            << "CONSULTA REALIZADA CORRECTAMENTE\n"
            << "==========================================\n";

        return 0;

    } catch (const std::exception& error) {

        std::cerr
            << "\nERROR: "
            << error.what()
            << "\n";

        return 1;

    }

}