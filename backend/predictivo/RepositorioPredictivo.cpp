#include "predictivo/RepositorioPredictivo.hpp"

#include "db/BaseDatos.h"

#include <pqxx/pqxx>

#include <cmath>
#include <stdexcept>
#include <limits>


namespace {

    // ==============================================
    // VALIDAR IDENTIFICADOR
    // ==============================================

    int convertirId(
        const std::string& identificador
    ) {

        if (identificador.empty()) {

            throw std::invalid_argument(
                "El identificador de inscripcion "
                "no puede estar vacio."
            );

        }

        for (const char caracter : identificador) {

            if (
                caracter < '0' ||
                caracter > '9'
            ) {

                throw std::invalid_argument(
                    "El identificador de inscripcion "
                    "debe ser numerico."
                );

            }

        }

        long long valor = 0;

        try {

            valor = std::stoll(identificador);

        } catch (const std::exception&) {

            throw std::invalid_argument(
                "El identificador de inscripcion "
                "no es valido."
            );

        }

        if (
            valor <= 0 ||
            valor > std::numeric_limits<int>::max()
        ) {

            throw std::invalid_argument(
                "El identificador de inscripcion "
                "se encuentra fuera del rango permitido."
            );

        }

        return static_cast<int>(valor);

    }


    // ==============================================
    // CONSULTA PREDICTIVA
    // ==============================================

    constexpr const char* CONSULTA_PREDICTIVA = R"SQL(

        WITH inscripcion_base AS (

            SELECT

                i.id_inscripcion,
                i.id_curso,
                i.rut_estudiante,
                i.intentos_previos,
                i.resultado_academico,
                i.fecha_inscripcion,
                i.fecha_retiro,

                c.estado AS curso_activo,
                c.rut_funcionario AS rut_docente,

                a.id_asignatura,
                a.nombre AS nombre_asignatura,

                p.fecha_inicio AS fecha_inicio_periodo,

                p.fecha_inicio + $2::integer
                    AS fecha_corte,

                CURRENT_DATE - p.fecha_inicio
                    AS dias_transcurridos

            FROM academia.inscripcion_academica i

            JOIN academia.curso c
                ON c.id_curso = i.id_curso

            JOIN academia.periodo_academico p
                ON p.id_periodo = c.id_periodo

            JOIN academia.asignatura a
                ON a.id_asignatura = c.id_asignatura

            WHERE i.id_inscripcion = $1::integer

        ),

        entregas_tempranas AS (

            SELECT

                re.id_inscripcion,

                re.id_evaluacion,

                ev.ponderacion,

                CASE

                    WHEN re.calificacion IS NOT NULL

                    AND ev.fecha_fin >=
                        ib.fecha_inicio_periodo

                    AND ev.fecha_fin <=
                        ib.fecha_corte

                    THEN re.calificacion

                    ELSE NULL

                END AS calificacion_utilizable

            FROM inscripcion_base ib

            JOIN academia.resultado_evaluacion re
                ON re.id_inscripcion =
                   ib.id_inscripcion

            JOIN academia.evaluacion ev
                ON ev.id_evaluacion =
                   re.id_evaluacion

                AND ev.id_curso =
                    ib.id_curso

            WHERE re.calificacion_transferida = FALSE

            AND re.dia_entrega BETWEEN
                0 AND $2::integer

        ),

        variables AS (

            SELECT

                id_inscripcion,

                AVG(calificacion_utilizable)
                    ::double precision
                    AS promedio_dia_60,

                COUNT(*)::integer
                    AS evaluaciones_entregadas,

                COUNT(calificacion_utilizable)
                    ::integer
                    AS calificaciones_conocidas,

                (
                    COUNT(*) -
                    COUNT(calificacion_utilizable)
                )::integer
                    AS calificaciones_desconocidas,

                SUM(ponderacion)::double precision
                    AS ponderacion_entregada

            FROM entregas_tempranas

            GROUP BY id_inscripcion

        )

        SELECT

            ib.id_inscripcion::text
                AS id_inscripcion,

            ib.id_curso::text
                AS id_curso,

            ib.rut_estudiante,

            ib.rut_docente,

            ib.id_asignatura,

            ib.nombre_asignatura,

            ib.curso_activo,

            ib.resultado_academico,

            ib.fecha_inicio_periodo::text
                AS fecha_inicio_periodo,

            ib.fecha_inscripcion::text
                AS fecha_inscripcion,

            ib.fecha_retiro::text
                AS fecha_retiro,

            ib.fecha_corte::text
                AS fecha_corte,

            ib.dias_transcurridos,

            v.promedio_dia_60,

            COALESCE(
                v.evaluaciones_entregadas,
                0
            ) AS evaluaciones_entregadas,

            COALESCE(
                v.calificaciones_conocidas,
                0
            ) AS calificaciones_conocidas,

            COALESCE(
                v.calificaciones_desconocidas,
                0
            ) AS calificaciones_desconocidas,

            COALESCE(
                v.ponderacion_entregada,
                0.0
            ) AS ponderacion_entregada,

            ib.intentos_previos
                AS num_of_prev_attempts

        FROM inscripcion_base ib

        LEFT JOIN variables v
            ON v.id_inscripcion =
               ib.id_inscripcion

    )SQL";


    // ==============================================
    // VALIDAR VARIABLES RECUPERADAS
    // ==============================================

    void validarVariables(
        const DatosPredictivos& datos
    ) {

        if (
            datos.evaluacionesEntregadas < 0 ||
            datos.calificacionesConocidas < 0 ||
            datos.calificacionesDesconocidas < 0 ||
            datos.intentosPrevios < 0 ||
            datos.intentosPrevios > 32767
        ) {

            throw std::runtime_error(
                "Se recuperaron cantidades "
                "academicas invalidas."
            );

        }


        if (
            static_cast<long long>(
                datos.calificacionesConocidas
            ) +
            datos.calificacionesDesconocidas
            != datos.evaluacionesEntregadas
        ) {

            throw std::runtime_error(
                "Las cantidades de evaluaciones "
                "no son consistentes."
            );

        }


        if (
            !std::isfinite(
                datos.ponderacionEntregada
            ) ||
            datos.ponderacionEntregada < 0.0 ||
            datos.ponderacionEntregada > 100.0
        ) {

            throw std::runtime_error(
                "La ponderacion entregada "
                "no es valida."
            );

        }


        if (
            datos.evaluacionesEntregadas == 0 &&
            datos.ponderacionEntregada != 0.0
        ) {

            throw std::runtime_error(
                "Una inscripcion sin entregas "
                "no puede poseer ponderacion entregada."
            );

        }


        if (datos.promedioDia60.has_value()) {

            const double promedio =
                datos.promedioDia60.value();

            if (
                !std::isfinite(promedio) ||
                promedio < 1.0 ||
                promedio > 7.0
            ) {

                throw std::runtime_error(
                    "El promedio academico "
                    "no es valido."
                );

            }

        }


        if (
            datos.calificacionesConocidas == 0 &&
            datos.promedioDia60.has_value()
        ) {

            throw std::runtime_error(
                "No puede existir un promedio "
                "sin calificaciones conocidas."
            );

        }


        if (
            datos.calificacionesConocidas > 0 &&
            !datos.promedioDia60.has_value()
        ) {

            throw std::runtime_error(
                "Existen calificaciones conocidas "
                "sin un promedio asociado."
            );

        }

    }

}


// ==================================================
// CONVERTIR VARIABLES A JSON
// ==================================================

nlohmann::json DatosPredictivos::variablesJson() const {

    validarVariables(*this);

    nlohmann::json variables = {

        {
            "evaluaciones_entregadas",
            evaluacionesEntregadas
        },

        {
            "calificaciones_conocidas",
            calificacionesConocidas
        },

        {
            "calificaciones_desconocidas",
            calificacionesDesconocidas
        },

        {
            "ponderacion_entregada",
            ponderacionEntregada
        },

        {
            "num_of_prev_attempts",
            intentosPrevios
        }

    };


    if (promedioDia60.has_value()) {

        variables["promedio_dia_60"] =
            promedioDia60.value();

    } else {

        variables["promedio_dia_60"] =
            nullptr;

    }

    return variables;

}


// ==================================================
// OBTENER DATOS PREDICTIVOS
// ==================================================

std::optional<DatosPredictivos>
RepositorioPredictivo::obtenerDatos(
    const std::string& idInscripcion
) const {

    const int identificador =
        convertirId(idInscripcion);


    // Abrir una conexion independiente.

    BaseDatos baseDatos;

    auto conexion =
        baseDatos.conectar();


    // Transaccion exclusivamente de lectura.

    pqxx::read_transaction transaccion(
        conexion
    );


    // Ejecutar la consulta parametrizada.

    const pqxx::result resultado =
        transaccion.exec(

            CONSULTA_PREDICTIVA,

            pqxx::params{
                identificador,
                DIA_CORTE
            }

        );


    // La inscripcion solicitada no existe.

    if (resultado.empty()) {

        transaccion.commit();

        return std::nullopt;

    }


    // Debe existir exactamente una fila.

    if (resultado.size() != 1) {

        throw std::runtime_error(
            "La consulta predictiva devolvio "
            "una cantidad inesperada de registros."
        );

    }


    const auto fila =
        resultado[0];


    DatosPredictivos datos;


    // ==============================================
    // IDENTIFICACION ACADEMICA
    // ==============================================

    datos.idInscripcion =
        fila["id_inscripcion"].as<std::string>();

    datos.idCurso =
        fila["id_curso"].as<std::string>();

    datos.rutEstudiante =
        fila["rut_estudiante"].as<std::string>();

    datos.rutDocente =
        fila["rut_docente"].as<std::string>();

    datos.idAsignatura =
        fila["id_asignatura"].as<std::string>();

    datos.nombreAsignatura =
        fila["nombre_asignatura"].as<std::string>();


    // ==============================================
    // CONTEXTO ACADEMICO
    // ==============================================

    datos.cursoActivo =
        fila["curso_activo"].as<bool>();

    datos.resultadoAcademico =
        BaseDatos::textoOpcional(
            fila["resultado_academico"]
        );

    datos.fechaInicioPeriodo =
        fila["fecha_inicio_periodo"]
            .as<std::string>();

    datos.fechaInscripcion =
        fila["fecha_inscripcion"]
            .as<std::string>();

    datos.fechaRetiro =
        BaseDatos::textoOpcional(
            fila["fecha_retiro"]
        );

    datos.fechaCorte =
        fila["fecha_corte"]
            .as<std::string>();

    datos.diasTranscurridos =
        fila["dias_transcurridos"]
            .as<int>();


    // ==============================================
    // VARIABLES PREDICTIVAS
    // ==============================================

    if (!fila["promedio_dia_60"].is_null()) {

        datos.promedioDia60 =
            fila["promedio_dia_60"]
                .as<double>();

    } else {

        datos.promedioDia60 =
            std::nullopt;

    }


    datos.evaluacionesEntregadas =
        fila["evaluaciones_entregadas"]
            .as<int>();

    datos.calificacionesConocidas =
        fila["calificaciones_conocidas"]
            .as<int>();

    datos.calificacionesDesconocidas =
        fila["calificaciones_desconocidas"]
            .as<int>();

    datos.ponderacionEntregada =
        fila["ponderacion_entregada"]
            .as<double>();

    datos.intentosPrevios =
        fila["num_of_prev_attempts"]
            .as<int>();


    // ==============================================
    // VALIDACION Y FINALIZACION
    // ==============================================

    validarVariables(datos);

    transaccion.commit();

    return datos;

}