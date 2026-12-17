#include "GestorEvaluaciones.hpp"
#include "../util/ValidadorRut.hpp"

#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <charconv>
#include <system_error>
#include <cstddef>


namespace {

    // ==============================================
    // FUNCIONES AUXILIARES
    // ==============================================

    std::string recortar(
        const std::string& valor
    ) {

        const auto inicio =
            valor.find_first_not_of(" \t\r\n");

        if (inicio == std::string::npos) {
            return "";
        }

        const auto fin =
            valor.find_last_not_of(" \t\r\n");

        return valor.substr(
            inicio,
            fin - inicio + 1
        );
    }


    std::size_t longitudTexto(
        const std::string& valor
    ) {

        std::size_t longitud = 0;

        for (unsigned char caracter : valor) {

            if ((caracter & 0xC0) != 0x80) {
                ++longitud;
            }
        }

        return longitud;
    }


    void requerido(
        const std::string& valor,
        std::size_t maximo,
        const std::string& campo
    ) {

        if (
            recortar(valor).empty() ||
            valor.find('\0') != std::string::npos ||
            longitudTexto(valor) > maximo
        ) {

            throw std::invalid_argument(
                campo + " no es valido."
            );
        }
    }


    void identificadorValido(
        const std::string& identificador,
        const std::string& campo
    ) {

        if (
            identificador.empty() ||
            identificador.front() < '1' ||
            identificador.front() > '9'
        ) {

            throw std::invalid_argument(
                campo + " no es valido."
            );
        }

        int numero = 0;

        const char* inicio =
            identificador.data();

        const char* fin =
            inicio + identificador.size();

        const auto resultado =
            std::from_chars(inicio, fin, numero);

        if (
            resultado.ec != std::errc{} ||
            resultado.ptr != fin ||
            numero <= 0
        ) {

            throw std::invalid_argument(
                campo + " no es valido."
            );
        }
    }


    std::string normalizarRut(
        const std::string& rut
    ) {

        const std::string normalizado =
            ValidadorRut::normalizar(rut);

        if (!ValidadorRut::validar(normalizado)) {

            throw std::invalid_argument(
                "RUT del estudiante no valido."
            );
        }

        return normalizado;
    }


    // ==============================================
    // VALIDACION DE FECHAS
    // ==============================================

    bool esBisiesto(int anio) {

        return
            (anio % 400 == 0) ||
            (
                anio % 4 == 0 &&
                anio % 100 != 0
            );
    }


    bool fechaISOValida(
        const std::string& fecha
    ) {

        if (
            fecha.size() != 10 ||
            fecha[4] != '-' ||
            fecha[7] != '-'
        ) {
            return false;
        }

        for (
            std::size_t i = 0;
            i < fecha.size();
            ++i
        ) {

            if (i == 4 || i == 7) {
                continue;
            }

            if (
                fecha[i] < '0' ||
                fecha[i] > '9'
            ) {
                return false;
            }
        }

        const int anio =
            std::stoi(fecha.substr(0, 4));

        const int mes =
            std::stoi(fecha.substr(5, 2));

        const int dia =
            std::stoi(fecha.substr(8, 2));

        if (
            anio < 1 ||
            mes < 1 ||
            mes > 12 ||
            dia < 1
        ) {
            return false;
        }

        const int diasPorMes[] = {

            31, 28, 31, 30,
            31, 30, 31, 31,
            30, 31, 30, 31
        };

        int maximo =
            diasPorMes[mes - 1];

        if (mes == 2 && esBisiesto(anio)) {
            maximo = 29;
        }

        return dia <= maximo;
    }


    void validarFecha(
        const std::string& fecha,
        const std::string& campo
    ) {

        if (!fechaISOValida(fecha)) {

            throw std::invalid_argument(
                campo +
                " debe ser una fecha valida "
                "con formato YYYY-MM-DD."
            );
        }
    }


    // ==============================================
    // VALIDACION DE NUMEROS DECIMALES
    // ==============================================

    int decimalACentesimas(
        const std::string& valor,
        const std::string& campo
    ) {

        if (
            valor.empty() ||
            valor.size() > 6
        ) {

            throw std::invalid_argument(
                campo + " no es valido."
            );
        }

        int parteEntera = 0;

        int parteDecimal = 0;

        int cantidadEnteros = 0;

        int cantidadDecimales = 0;

        bool puntoEncontrado = false;


        for (char caracter : valor) {

            if (caracter == '.') {

                if (
                    puntoEncontrado ||
                    cantidadEnteros == 0
                ) {

                    throw std::invalid_argument(
                        campo +
                        " tiene un formato decimal "
                        "no valido."
                    );
                }

                puntoEncontrado = true;

                continue;
            }


            if (
                caracter < '0' ||
                caracter > '9'
            ) {

                throw std::invalid_argument(
                    campo +
                    " debe ser un numero decimal."
                );
            }


            const int digito =
                caracter - '0';


            if (!puntoEncontrado) {

                ++cantidadEnteros;

                if (cantidadEnteros > 3) {

                    throw std::invalid_argument(
                        campo +
                        " fuera del rango permitido."
                    );
                }

                parteEntera =
                    parteEntera * 10 + digito;

            } else {

                ++cantidadDecimales;

                if (cantidadDecimales > 2) {

                    throw std::invalid_argument(
                        campo +
                        " admite un maximo "
                        "de dos decimales."
                    );
                }

                parteDecimal =
                    parteDecimal * 10 + digito;
            }
        }


        if (
            cantidadEnteros == 0 ||
            (
                puntoEncontrado &&
                cantidadDecimales == 0
            )
        ) {

            throw std::invalid_argument(
                campo +
                " tiene un formato no valido."
            );
        }


        if (cantidadDecimales == 1) {

            parteDecimal *= 10;
        }


        return
            parteEntera * 100 +
            parteDecimal;
    }


    std::string centesimasADecimal(
        int valor
    ) {

        const int parteEntera =
            valor / 100;

        const int parteDecimal =
            valor % 100;

        return

            std::to_string(parteEntera) +

            "." +

            (parteDecimal < 10 ? "0" : "") +

            std::to_string(parteDecimal);
    }


    std::string validarDecimal(
        const std::string& valor,
        int minimo,
        int maximo,
        const std::string& campo
    ) {

        const int centesimas =
            decimalACentesimas(
                recortar(valor),
                campo
            );

        if (
            centesimas < minimo ||
            centesimas > maximo
        ) {

            throw std::invalid_argument(
                campo +
                " fuera del rango permitido."
            );
        }

        return centesimasADecimal(
            centesimas
        );
    }


    // ==============================================
    // VALIDACION DE EVALUACIONES
    // ==============================================

    void prepararEvaluacion(
        EvaluacionAcademica& evaluacion
    ) {

        evaluacion.nombre =
            recortar(evaluacion.nombre);

        evaluacion.tipoEvaluacion =
            recortar(evaluacion.tipoEvaluacion);

        evaluacion.fechaInicio =
            recortar(evaluacion.fechaInicio);

        evaluacion.fechaFin =
            recortar(evaluacion.fechaFin);

        evaluacion.idCurso =
            recortar(evaluacion.idCurso);


        requerido(
            evaluacion.nombre,
            150,
            "Nombre de la evaluacion"
        );


        requerido(
            evaluacion.tipoEvaluacion,
            50,
            "Tipo de evaluacion"
        );


        identificadorValido(
            evaluacion.idCurso,
            "Identificador del curso"
        );


        validarFecha(
            evaluacion.fechaInicio,
            "Fecha de inicio"
        );


        validarFecha(
            evaluacion.fechaFin,
            "Fecha de termino"
        );


        if (
            evaluacion.fechaFin <
            evaluacion.fechaInicio
        ) {

            throw std::invalid_argument(
                "La fecha de termino no puede "
                "ser anterior a la fecha de inicio."
            );
        }


        evaluacion.ponderacion =
            validarDecimal(
                evaluacion.ponderacion,
                0,
                10000,
                "Ponderacion"
            );
    }


    // ==============================================
    // VALIDACION DE RESULTADOS
    // ==============================================

    void prepararResultado(
        ResultadoEvaluacion& resultado
    ) {

        resultado.idInscripcion =
            recortar(resultado.idInscripcion);

        resultado.idEvaluacion =
            recortar(resultado.idEvaluacion);


        identificadorValido(
            resultado.idInscripcion,
            "Identificador de la inscripcion"
        );


        identificadorValido(
            resultado.idEvaluacion,
            "Identificador de la evaluacion"
        );


        if (resultado.diaEntrega.has_value()) {

            const int dia =
                resultado.diaEntrega.value();

            if (dia < 0 || dia > 32767) {

                throw std::invalid_argument(
                    "Dia de entrega fuera "
                    "del rango permitido."
                );
            }
        }


        if (resultado.calificacion.has_value()) {

            resultado.calificacion =
                validarDecimal(
                    resultado.calificacion.value(),
                    100,
                    700,
                    "Calificacion"
                );
        }


        if (
            resultado.calificacionTransferida &&
            !resultado.calificacion.has_value()
        ) {

            throw std::invalid_argument(
                "Una calificacion transferida "
                "debe contener una calificacion."
            );
        }
    }

}


// ==================================================
// EVALUACIONES
// ==================================================


std::vector<EvaluacionAcademica>
GestorEvaluaciones::evaluaciones(
    const std::string& idCurso
) const {

    identificadorValido(
        idCurso,
        "Identificador del curso"
    );

    return repo_.evaluaciones(idCurso);
}


std::optional<EvaluacionAcademica>
GestorEvaluaciones::obtenerEvaluacion(
    const std::string& idEvaluacion
) const {

    identificadorValido(
        idEvaluacion,
        "Identificador de la evaluacion"
    );

    return repo_.obtenerEvaluacion(
        idEvaluacion
    );
}


bool GestorEvaluaciones::crearEvaluacion(
    const EvaluacionAcademica& evaluacion
) const {

    EvaluacionAcademica datos = evaluacion;

    datos.idEvaluacion.clear();

    prepararEvaluacion(datos);

    return repo_.crearEvaluacion(datos);
}


bool GestorEvaluaciones::editarEvaluacion(
    const EvaluacionAcademica& evaluacion
) const {

    EvaluacionAcademica datos = evaluacion;

    identificadorValido(
        datos.idEvaluacion,
        "Identificador de la evaluacion"
    );

    prepararEvaluacion(datos);

    return repo_.editarEvaluacion(datos);
}


bool GestorEvaluaciones::eliminarEvaluacion(
    const std::string& idEvaluacion
) const {

    identificadorValido(
        idEvaluacion,
        "Identificador de la evaluacion"
    );

    return repo_.eliminarEvaluacion(
        idEvaluacion
    );
}


// ==================================================
// RESULTADOS DE EVALUACION
// ==================================================


std::vector<ResultadoEvaluacion>
GestorEvaluaciones::resultados(
    const std::string& idCurso,
    const std::string& idEvaluacion,
    const std::string& idInscripcion,
    const std::string& rutEstudiante
) const {

    std::string curso =
        recortar(idCurso);

    std::string evaluacion =
        recortar(idEvaluacion);

    std::string inscripcion =
        recortar(idInscripcion);

    std::string estudiante =
        recortar(rutEstudiante);


    if (!curso.empty()) {

        identificadorValido(
            curso,
            "Identificador del curso"
        );
    }


    if (!evaluacion.empty()) {

        identificadorValido(
            evaluacion,
            "Identificador de la evaluacion"
        );
    }


    if (!inscripcion.empty()) {

        identificadorValido(
            inscripcion,
            "Identificador de la inscripcion"
        );
    }


    if (!estudiante.empty()) {

        estudiante =
            normalizarRut(estudiante);
    }


    return repo_.resultados(
        curso,
        evaluacion,
        inscripcion,
        estudiante
    );
}


std::optional<ResultadoEvaluacion>
GestorEvaluaciones::obtenerResultado(
    const std::string& idInscripcion,
    const std::string& idEvaluacion
) const {

    identificadorValido(
        idInscripcion,
        "Identificador de la inscripcion"
    );


    identificadorValido(
        idEvaluacion,
        "Identificador de la evaluacion"
    );


    return repo_.obtenerResultado(
        idInscripcion,
        idEvaluacion
    );
}


bool GestorEvaluaciones::registrarResultado(
    const ResultadoEvaluacion& resultado
) const {

    ResultadoEvaluacion datos = resultado;

    prepararResultado(datos);

    return repo_.registrarResultado(datos);
}


bool GestorEvaluaciones::editarResultado(
    const ResultadoEvaluacion& resultado
) const {

    ResultadoEvaluacion datos = resultado;

    prepararResultado(datos);

    return repo_.editarResultado(datos);
}


bool GestorEvaluaciones::eliminarResultado(
    const std::string& idInscripcion,
    const std::string& idEvaluacion
) const {

    identificadorValido(
        idInscripcion,
        "Identificador de la inscripcion"
    );


    identificadorValido(
        idEvaluacion,
        "Identificador de la evaluacion"
    );


    return repo_.eliminarResultado(
        idInscripcion,
        idEvaluacion
    );
}