#include "predictivo/GestorPredictivo.hpp"

#include "generativo/GeneradorRecomendaciones.hpp"

#include <cmath>
#include <string>
#include <vector>


namespace {

    using Json = nlohmann::json;

    constexpr int DIA_CORTE = 60;

    constexpr double UMBRAL_MODELO = 0.25;

    constexpr double TOLERANCIA = 0.000001;

    constexpr const char* VERSION_MODELO = "2.0.0";


    const std::vector<std::string> VARIABLES_ESPERADAS = {

        "promedio_dia_60",
        "evaluaciones_entregadas",
        "calificaciones_conocidas",
        "calificaciones_desconocidas",
        "ponderacion_entregada",
        "num_of_prev_attempts"

    };


    // ==========================================
    // VALIDACIONES AUXILIARES
    // ==========================================

    void exigir(
        bool condicion,
        const std::string& mensaje
    ) {

        if (!condicion) {

            throw ErrorGestorPredictivo(
                CodigoErrorPredictivo::RESPUESTA_INVALIDA,
                mensaje
            );

        }

    }


    bool esNumeroFinito(const Json& valor) {

        return valor.is_number() &&
            std::isfinite(valor.get<double>());

    }


    bool esNumeroEnRango(
        const Json& valor,
        double minimo,
        double maximo
    ) {

        if (!esNumeroFinito(valor)) {

            return false;

        }

        const double numero =
            valor.get<double>();

        return numero >= minimo &&
            numero <= maximo;

    }


    bool esTextoValido(const Json& valor) {

        return valor.is_string() &&
            !valor.get_ref<const std::string&>().empty();

    }


    bool esListaDeTextos(const Json& valor) {

        if (!valor.is_array()) {

            return false;

        }

        for (const auto& elemento : valor) {

            if (!esTextoValido(elemento)) {

                return false;

            }

        }

        return true;

    }


    bool esVariableEsperada(
        const std::string& variable
    ) {

        for (const auto& esperada :
            VARIABLES_ESPERADAS) {

            if (variable == esperada) {

                return true;

            }

        }

        return false;

    }


    void exigirCampo(
        const Json& respuesta,
        const std::string& campo
    ) {

        exigir(
            respuesta.is_object() &&
            respuesta.contains(campo),
            "La respuesta predictiva no contiene el campo: "
                + campo
        );

    }

}


// ==============================================
// ERROR DEL GESTOR PREDICTIVO
// ==============================================

ErrorGestorPredictivo::ErrorGestorPredictivo(
    CodigoErrorPredictivo codigo,
    const std::string& mensaje
)
    : std::runtime_error(mensaje),
      codigoError(codigo) {

}


CodigoErrorPredictivo
ErrorGestorPredictivo::codigo() const noexcept {

    return codigoError;

}


// ==============================================
// VALIDAR ELEGIBILIDAD ACADEMICA
// ==============================================

void GestorPredictivo::validarElegibilidad(
    const DatosPredictivos& datos
) {

    // ------------------------------------------
    // INSCRIPCION RETIRADA
    // ------------------------------------------

    if (
        datos.fechaRetiro.has_value() ||
        datos.resultadoAcademico.value_or("")
            == "Retirado"
    ) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::INSCRIPCION_RETIRADA,
            "No se pueden generar predicciones "
            "para inscripciones retiradas."
        );

    }


    // ------------------------------------------
    // CURSO CERRADO
    // ------------------------------------------

    if (!datos.cursoActivo) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::CURSO_CERRADO,
            "No se pueden generar predicciones "
            "para cursos cerrados."
        );

    }


    // ------------------------------------------
    // RESULTADO ACADEMICO DEFINITIVO
    // ------------------------------------------

    if (datos.resultadoAcademico.has_value()) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                RESULTADO_ACADEMICO_DEFINITIVO,
            "La inscripcion ya posee un "
            "resultado academico definitivo."
        );

    }


    // ------------------------------------------
    // PERIODO NO INICIADO
    // ------------------------------------------

    if (datos.diasTranscurridos < 0) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                PERIODO_NO_INICIADO,
            "El periodo academico todavia "
            "no ha comenzado."
        );

    }


    // ------------------------------------------
    // CORTE TEMPORAL NO COMPLETADO
    // ------------------------------------------

    if (datos.diasTranscurridos <= DIA_CORTE) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                CORTE_NO_COMPLETADO,
            "La prediccion estara disponible "
            "desde el dia 61 del periodo academico."
        );

    }


    // ------------------------------------------
    // INSCRIPCION POSTERIOR AL CORTE
    // ------------------------------------------

    if (datos.fechaInscripcion > datos.fechaCorte) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                INSCRIPCION_POSTERIOR_AL_CORTE,
            "La inscripcion fue realizada "
            "despues del corte temporal del modelo."
        );

    }

}


// ==============================================
// CONSULTAR SALUD DEL SERVICIO
// ==============================================

nlohmann::json
GestorPredictivo::consultarSalud() const {

    try {

        ClientePredictivo cliente;

        const auto respuesta =
            cliente.salud();

        validarRespuestaSalud(respuesta);

        return {

            {"estado", respuesta.at("estado")},

            {"servicio", respuesta.at("servicio")}

        };

    } catch (const ErrorClientePredictivo&) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                SERVICIO_NO_DISPONIBLE,
            "El servicio de inteligencia artificial "
            "no se encuentra disponible."
        );

    }

}


// ==============================================
// CONSULTAR INFORMACION DEL MODELO
// ==============================================

nlohmann::json
GestorPredictivo::consultarModelo() const {

    try {

        ClientePredictivo cliente;

        const auto respuesta =
            cliente.modelo();

        validarRespuestaModelo(respuesta);

        return respuesta;

    } catch (const ErrorClientePredictivo&) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                SERVICIO_NO_DISPONIBLE,
            "No fue posible consultar la "
            "informacion del modelo predictivo."
        );

    }

}


// ==============================================
// OBTENER PREDICCION ACADEMICA
// ==============================================

nlohmann::json GestorPredictivo::obtenerPrediccion(
    const std::string& idInscripcion
) const {

    return predecirConDatos(
        cargarDatos(idInscripcion)
    );

}


// ==============================================
// RECUPERAR DATOS DESDE POSTGRESQL
// ==============================================

DatosPredictivos GestorPredictivo::cargarDatos(
    const std::string& idInscripcion
) const {

    auto resultado =
        repositorio.obtenerDatos(
            idInscripcion
        );

    if (!resultado.has_value()) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                INSCRIPCION_NO_ENCONTRADA,
            "La inscripcion academica "
            "solicitada no existe."
        );

    }

    return std::move(resultado.value());

}


// ==============================================
// PREDICCION A PARTIR DE DATOS YA CARGADOS
// ==============================================

nlohmann::json GestorPredictivo::predecirConDatos(
    const DatosPredictivos& datos
) {

    // ------------------------------------------
    // VALIDAR CONTEXTO ACADEMICO
    // ------------------------------------------

    validarElegibilidad(datos);


    // ------------------------------------------
    // CONSTRUIR VARIABLES PREDICTIVAS
    // ------------------------------------------

    const auto variables =
        datos.variablesJson();


    // ------------------------------------------
    // SOLICITAR PREDICCION A FASTAPI
    // ------------------------------------------

    try {

        ClientePredictivo cliente;

        const auto prediccion =
            cliente.predecir(variables);


        // --------------------------------------
        // VALIDAR RESPUESTA
        // --------------------------------------

        validarRespuestaPrediccion(
            prediccion
        );


        // --------------------------------------
        // CONSTRUIR RESULTADO FINAL
        // --------------------------------------

        return construirResultado(
            datos,
            prediccion
        );

    } catch (const ErrorClientePredictivo&) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                SERVICIO_NO_DISPONIBLE,
            "No fue posible obtener una "
            "prediccion del servicio de IA."
        );

    }

}


// ==============================================
// OBTENER RECOMENDACIONES ACADEMICAS
// ==============================================

nlohmann::json GestorPredictivo::obtenerRecomendaciones(
    const std::string& idInscripcion,
    const std::function<
        void(const DatosPredictivos&)
    >& autorizar,
    bool audienciaEstudiante
) const {

    const DatosPredictivos datos =
        cargarDatos(idInscripcion);


    // ------------------------------------------
    // CONTROL DE ACCESO ANTES DE GENERAR
    // ------------------------------------------

    autorizar(datos);


    // ------------------------------------------
    // RESULTADO PREDICTIVO (BASE DEL ANALISIS)
    // ------------------------------------------

    const Json prediccion =
        predecirConDatos(datos);

    const Json& resultado =
        prediccion.at("resultado_predictivo");


    // ------------------------------------------
    // SOLICITUD AL MOTOR DE RECOMENDACIONES
    // ------------------------------------------
    //
    // Sin RUT, nombres ni identificadores.

    const Json solicitud = {

        {
            "audiencia",
            audienciaEstudiante
                ? "estudiante"
                : "personal"
        },

        {"nombre_asignatura", datos.nombreAsignatura},

        {"dias_transcurridos", datos.diasTranscurridos},

        {"variables", datos.variablesJson()},

        {
            "estado_prediccion",
            resultado.at("estado_prediccion")
        },

        {
            "clasificacion",
            resultado.at("clasificacion")
        },

        {
            "porcentaje_reprobacion",
            resultado.at("porcentaje_reprobacion")
        },

        {
            "genera_alerta",
            resultado.at("genera_alerta")
        }

    };

    Json recomendaciones;

    try {

        ClientePredictivo cliente;

        recomendaciones =
            cliente.recomendar(solicitud);

    } catch (const ErrorClientePredictivo&) {

        throw ErrorGestorPredictivo(
            CodigoErrorPredictivo::
                RECOMENDACIONES_NO_DISPONIBLES,
            "No fue posible obtener las "
            "recomendaciones del servicio de IA."
        );

    }

    validarRespuestaRecomendacion(
        recomendaciones
    );


    // ------------------------------------------
    // REDACCION CON IA GENERATIVA (OPCIONAL)
    // ------------------------------------------
    //
    // Si esta deshabilitada o falla, devuelve
    // las mismas recomendaciones de las reglas.

    recomendaciones =
        GeneradorRecomendaciones().generar(
            solicitud,
            recomendaciones
        );


    // ------------------------------------------
    // RESPUESTA PARA EL CONTROLADOR
    // ------------------------------------------

    Json respuesta = {

        {
            "contexto_academico",
            prediccion.at("contexto_academico")
        },

        {"recomendaciones", recomendaciones}

    };

    // El estudiante no recibe el resultado
    // del modelo predictivo experimental.

    if (audienciaEstudiante) {

        respuesta["contexto_academico"] = {

            {"id_inscripcion", datos.idInscripcion},

            {"nombre_asignatura", datos.nombreAsignatura},

            {"fecha_corte", datos.fechaCorte}

        };

    } else {

        respuesta["variables_predictivas"] =
            prediccion.at("variables_predictivas");

        respuesta["resultado_predictivo"] =
            resultado;

    }

    return respuesta;

}


// ==============================================
// VALIDAR RESPUESTA DE RECOMENDACIONES
// ==============================================

void GestorPredictivo::validarRespuestaRecomendacion(
    const nlohmann::json& respuesta
) {

    exigirCampo(respuesta, "resumen");

    exigirCampo(respuesta, "recomendaciones");

    exigirCampo(respuesta, "modelo");

    exigirCampo(respuesta, "advertencias");

    exigir(
        esTextoValido(respuesta.at("resumen")),
        "El resumen de las recomendaciones "
        "no es valido."
    );

    exigir(
        esTextoValido(respuesta.at("modelo")),
        "La version del motor de reglas "
        "no es valida."
    );

    exigir(
        esListaDeTextos(respuesta.at("advertencias")),
        "Las advertencias de las recomendaciones "
        "no son validas."
    );

    const auto& lista =
        respuesta.at("recomendaciones");

    exigir(
        lista.is_array() &&
        !lista.empty() &&
        lista.size() <= 8,
        "La lista de recomendaciones no es valida."
    );

    for (const auto& item : lista) {

        exigirCampo(item, "titulo");

        exigirCampo(item, "descripcion");

        exigirCampo(item, "prioridad");

        exigirCampo(item, "responsable");

        exigir(
            esTextoValido(item.at("titulo")) &&
            esTextoValido(item.at("descripcion")),
            "Una recomendacion no tiene "
            "titulo o descripcion validos."
        );

        const auto& prioridad =
            item.at("prioridad");

        exigir(
            prioridad == "alta" ||
            prioridad == "media" ||
            prioridad == "baja",
            "La prioridad de una recomendacion "
            "no es valida."
        );

        const auto& responsable =
            item.at("responsable");

        exigir(
            responsable == "estudiante" ||
            responsable == "docente" ||
            responsable == "jefatura",
            "El responsable de una recomendacion "
            "no es valido."
        );

    }

}


// ==============================================
// VALIDAR RESPUESTA DE SALUD
// ==============================================

void GestorPredictivo::validarRespuestaSalud(
    const nlohmann::json& respuesta
) {

    exigirCampo(respuesta, "estado");

    exigirCampo(respuesta, "servicio");

    exigir(
        respuesta.at("estado") == "disponible",
        "El estado del servicio predictivo "
        "no es valido."
    );

    exigir(
        respuesta.at("servicio") == "ia_predictiva",
        "La identidad del servicio predictivo "
        "no es valida."
    );

}


// ==============================================
// VALIDAR INFORMACION DEL MODELO
// ==============================================

void GestorPredictivo::validarRespuestaModelo(
    const nlohmann::json& respuesta
) {

    const std::vector<std::string> campos = {

        "nombre_modelo",
        "version",
        "algoritmo",
        "dataset",
        "estado",
        "dia_corte",
        "umbral",
        "variables_predictivas",
        "rangos_entrenamiento",
        "metricas_validacion",
        "metricas_prueba",
        "validado_con_datos_chilenos",
        "evaluacion_final_realizada"

    };

    for (const auto& campo : campos) {

        exigirCampo(respuesta, campo);

    }


    exigir(
        esTextoValido(respuesta.at("nombre_modelo")),
        "El nombre del modelo no es valido."
    );

    exigir(
        respuesta.at("version") == VERSION_MODELO,
        "La version del modelo no es compatible."
    );

    exigir(
        respuesta.at("algoritmo") ==
            "LogisticRegression",
        "El algoritmo predictivo no es compatible."
    );

    exigir(
        respuesta.at("dataset") == "OULAD",
        "El dataset del modelo no es compatible."
    );

    exigir(
        respuesta.at("estado") == "experimental",
        "El estado del modelo no es compatible."
    );

    exigir(
        respuesta.at("dia_corte").is_number_integer() &&
        respuesta.at("dia_corte") == DIA_CORTE,
        "El corte temporal del modelo no es valido."
    );

    exigir(
        esNumeroFinito(respuesta.at("umbral")) &&
        std::abs(
            respuesta.at("umbral").get<double>()
            - UMBRAL_MODELO
        ) <= TOLERANCIA,
        "El umbral del modelo no es compatible."
    );

    exigir(
        respuesta.at("variables_predictivas") ==
            Json(VARIABLES_ESPERADAS),
        "Las variables predictivas no coinciden "
        "con las variables esperadas."
    );

    exigir(
        respuesta.at("rangos_entrenamiento").is_object(),
        "Los rangos de entrenamiento no son validos."
    );

    exigir(
        respuesta.at("metricas_validacion").is_object() &&
        respuesta.at("metricas_prueba").is_object(),
        "Las metricas del modelo no son validas."
    );

    exigir(
        respuesta.at("validado_con_datos_chilenos")
            .is_boolean() &&
        respuesta.at("validado_con_datos_chilenos")
            == false,
        "El estado de validacion local "
        "no es compatible."
    );

    exigir(
        respuesta.at("evaluacion_final_realizada")
            .is_boolean() &&
        respuesta.at("evaluacion_final_realizada")
            == true,
        "El modelo no posee una evaluacion final."
    );

}


// ==============================================
// VALIDAR RESPUESTA DE PREDICCION
// ==============================================

void GestorPredictivo::validarRespuestaPrediccion(
    const nlohmann::json& respuesta
) {

    const std::vector<std::string> campos = {

        "probabilidad_reprobacion",
        "porcentaje_reprobacion",
        "prediccion",
        "clasificacion",
        "genera_alerta",
        "umbral",
        "dia_corte",
        "version_modelo",
        "modelo_experimental",
        "validado_con_datos_chilenos",
        "fuera_rango_entrenamiento",
        "variables_fuera_de_rango",
        "advertencias"

    };

    for (const auto& campo : campos) {

        exigirCampo(respuesta, campo);

    }


    // ------------------------------------------
    // PROBABILIDAD Y PORCENTAJE
    // ------------------------------------------

    exigir(
        esNumeroEnRango(
            respuesta.at("probabilidad_reprobacion"),
            0.0,
            1.0
        ),
        "La probabilidad de reprobacion no es valida."
    );

    exigir(
        esNumeroEnRango(
            respuesta.at("porcentaje_reprobacion"),
            0.0,
            100.0
        ),
        "El porcentaje de reprobacion no es valido."
    );

    const double probabilidad =
        respuesta.at("probabilidad_reprobacion")
            .get<double>();

    const double porcentaje =
        respuesta.at("porcentaje_reprobacion")
            .get<double>();

    exigir(
        std::abs(
            porcentaje - probabilidad * 100.0
        ) <= 0.005001,
        "La probabilidad y el porcentaje "
        "de reprobacion no coinciden."
    );


    // ------------------------------------------
    // VERSION, CORTE Y UMBRAL
    // ------------------------------------------

    exigir(
        respuesta.at("version_modelo") == VERSION_MODELO,
        "La version de la prediccion no es compatible."
    );

    exigir(
        respuesta.at("dia_corte").is_number_integer() &&
        respuesta.at("dia_corte") == DIA_CORTE,
        "El corte temporal de la prediccion "
        "no es valido."
    );

    exigir(
        esNumeroFinito(respuesta.at("umbral")) &&
        std::abs(
            respuesta.at("umbral").get<double>()
            - UMBRAL_MODELO
        ) <= TOLERANCIA,
        "El umbral de la prediccion no es valido."
    );


    // ------------------------------------------
    // CLASIFICACION Y ALERTA
    // ------------------------------------------

    exigir(
        respuesta.at("prediccion").is_number_integer() &&
        (
            respuesta.at("prediccion") == 0 ||
            respuesta.at("prediccion") == 1
        ),
        "La clase predictiva no es valida."
    );

    exigir(
        respuesta.at("genera_alerta").is_boolean(),
        "El indicador de alerta no es valido."
    );

    const bool alertaEsperada =
        probabilidad >= UMBRAL_MODELO;

    exigir(
        respuesta.at("genera_alerta").get<bool>()
            == alertaEsperada,
        "La alerta no coincide con el umbral."
    );

    exigir(
        respuesta.at("prediccion") ==
            (alertaEsperada ? 1 : 0),
        "La clase predictiva no coincide "
        "con la probabilidad."
    );

    exigir(
        respuesta.at("clasificacion") ==
            (
                alertaEsperada
                    ? "Riesgo de reprobacion"
                    : "Sin alerta"
            ),
        "La clasificacion predictiva "
        "no es compatible."
    );


    // ------------------------------------------
    // CARACTER EXPERIMENTAL
    // ------------------------------------------

    exigir(
        respuesta.at("modelo_experimental").is_boolean() &&
        respuesta.at("modelo_experimental") == true,
        "La prediccion no identifica "
        "el caracter experimental del modelo."
    );

    exigir(
        respuesta.at("validado_con_datos_chilenos")
            .is_boolean() &&
        respuesta.at("validado_con_datos_chilenos")
            == false,
        "El estado de validacion local "
        "de la prediccion no es valido."
    );


    // ------------------------------------------
    // CONTROL DE EXTRAPOLACION
    // ------------------------------------------

    exigir(
        respuesta.at("fuera_rango_entrenamiento")
            .is_boolean(),
        "El indicador de extrapolacion no es valido."
    );

    exigir(
        respuesta.at("variables_fuera_de_rango")
            .is_array(),
        "La lista de variables fuera de rango "
        "no es valida."
    );

    const auto& variablesFueraRango =
        respuesta.at("variables_fuera_de_rango");

    const bool fueraRango =
        respuesta.at("fuera_rango_entrenamiento")
            .get<bool>();

    exigir(
        fueraRango == !variablesFueraRango.empty(),
        "El indicador de extrapolacion no coincide "
        "con las variables informadas."
    );

    for (const auto& variable : variablesFueraRango) {

        exigirCampo(variable, "variable");

        exigirCampo(variable, "valor_recibido");

        exigirCampo(variable, "minimo_entrenamiento");

        exigirCampo(variable, "maximo_entrenamiento");

        exigir(
            esTextoValido(variable.at("variable")),
            "El nombre de una variable fuera "
            "de rango no es valido."
        );

        exigir(
            esVariableEsperada(
                variable.at("variable").get<std::string>()
            ),
            "Se informo una variable predictiva "
            "desconocida."
        );

        exigir(
            esNumeroFinito(
                variable.at("valor_recibido")
            ) &&
            esNumeroFinito(
                variable.at("minimo_entrenamiento")
            ) &&
            esNumeroFinito(
                variable.at("maximo_entrenamiento")
            ),
            "Los valores de extrapolacion "
            "no son validos."
        );

        const double valor =
            variable.at("valor_recibido")
                .get<double>();

        const double minimo =
            variable.at("minimo_entrenamiento")
                .get<double>();

        const double maximo =
            variable.at("maximo_entrenamiento")
                .get<double>();

        exigir(
            minimo <= maximo &&
            (valor < minimo || valor > maximo),
            "La variable informada no presenta "
            "una extrapolacion valida."
        );

    }


    // ------------------------------------------
    // ADVERTENCIAS
    // ------------------------------------------

    exigir(
        esListaDeTextos(respuesta.at("advertencias")) &&
        !respuesta.at("advertencias").empty(),
        "Las advertencias de la prediccion "
        "no son validas."
    );

}


// ==============================================
// CONSTRUIR RESULTADO PARA EL CONTROLADOR
// ==============================================

nlohmann::json GestorPredictivo::construirResultado(
    const DatosPredictivos& datos,
    const nlohmann::json& prediccion
) {

    const bool fueraRango =
        prediccion.at("fuera_rango_entrenamiento")
            .get<bool>();

    Json resultadoPredictivo = prediccion;


    // ------------------------------------------
    // CONTROL DE EXTRAPOLACION
    // ------------------------------------------

    if (fueraRango) {

        resultadoPredictivo["estado_prediccion"] =
            "abstencion";

        resultadoPredictivo["genera_alerta"] =
            false;

        resultadoPredictivo["prediccion"] =
            nullptr;

        resultadoPredictivo["clasificacion"] =
            "Prediccion no concluyente";

        resultadoPredictivo["probabilidad_reprobacion"] =
            nullptr;

        resultadoPredictivo["porcentaje_reprobacion"] =
            nullptr;

        resultadoPredictivo["advertencias"].push_back(

            "AcademIA se abstiene de emitir una "
            "clasificacion debido a que existen "
            "variables fuera del rango de entrenamiento."

        );

    } else {

        resultadoPredictivo["estado_prediccion"] =
            "disponible";

    }


    // ------------------------------------------
    // ADVERTENCIA SOBRE INSCRIPCIONES TARDIAS
    // ------------------------------------------

    if (
        datos.fechaInscripcion >
        datos.fechaInicioPeriodo
    ) {

        resultadoPredictivo["advertencias"].push_back(

            "La inscripcion fue realizada despues "
            "del inicio del periodo academico. "
            "La ventana de observacion del estudiante "
            "puede ser menor a la utilizada "
            "durante el entrenamiento."

        );

    }


    // ------------------------------------------
    // LIMITACION TEMPORAL DE LOS DATOS
    // ------------------------------------------

    resultadoPredictivo["advertencias"].push_back(

        "El calculo utiliza las calificaciones "
        "actualmente registradas y la fecha de "
        "termino de las evaluaciones. No se dispone "
        "de un historial de publicacion de notas "
        "para reconstruir exactamente el dia 60."

    );


    // ------------------------------------------
    // RESPUESTA FINAL
    // ------------------------------------------

    return {

        {
            "contexto_academico",
            {
                {
                    "id_inscripcion",
                    datos.idInscripcion
                },
                {
                    "id_curso",
                    datos.idCurso
                },
                {
                    "id_asignatura",
                    datos.idAsignatura
                },
                {
                    "nombre_asignatura",
                    datos.nombreAsignatura
                },
                {
                    "curso_activo",
                    datos.cursoActivo
                },
                {
                    "fecha_inicio_periodo",
                    datos.fechaInicioPeriodo
                },
                {
                    "fecha_inscripcion",
                    datos.fechaInscripcion
                },
                {
                    "fecha_corte",
                    datos.fechaCorte
                },
                {
                    "dias_transcurridos",
                    datos.diasTranscurridos
                }
            }
        },

        {
            "variables_predictivas",
            datos.variablesJson()
        },

        {
            "resultado_predictivo",
            resultadoPredictivo
        }

    };

}