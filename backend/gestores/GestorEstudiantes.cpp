#include "GestorEstudiantes.hpp"
#include "../repositorios/RepositorioEstudiantes.hpp"
#include "../util/ValidadorRut.hpp"

#include <cctype>
#include <ctime>
#include <stdexcept>
#include <utility>
#include <optional>
#include <string>

namespace {

    // ==================================================
    // FUNCIONES AUXILIARES
    // ==================================================

    bool vacio(const std::string& texto) {

        return texto.find_first_not_of(
            " \t\n\r"
        ) == std::string::npos;
    }

    std::string recortar(const std::string& texto) {

        const auto inicio =
            texto.find_first_not_of(" \t\n\r");

        if (inicio == std::string::npos) {
            return "";
        }

        const auto fin =
            texto.find_last_not_of(" \t\n\r");

        return texto.substr(
            inicio,
            fin - inicio + 1
        );
    }

    std::optional<std::string> limpiarOpcional(
        const std::optional<std::string>& valor
    ) {

        if (!valor.has_value()) {
            return std::nullopt;
        }

        std::string limpio = recortar(valor.value());

        if (limpio.empty()) {
            return std::nullopt;
        }

        return limpio;
    }

    bool longitudValida(
        const std::string& texto,
        std::size_t maximo
    ) {

        std::size_t caracteres = 0;

        // Contar caracteres UTF-8 en lugar de bytes.
        for (unsigned char caracter : texto) {

            if ((caracter & 0xC0) != 0x80) {
                ++caracteres;
            }
        }

        return caracteres <= maximo;
    }

    bool opcionalValido(
        const std::optional<std::string>& valor,
        std::size_t maximo
    ) {

        if (!valor.has_value()) {
            return true;
        }

        return longitudValida(
            valor.value(),
            maximo
        );
    }

    bool identificadorValido(
        const std::string& identificador
    ) {

        return !identificador.empty() &&
            identificador.front() != '0' &&
            identificador.find_first_not_of(
                "0123456789"
            ) == std::string::npos;
    }


    // ==================================================
    // VALIDACION DE FECHAS
    // ==================================================

    bool fechaISO(const std::string& fecha) {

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

            if (
                i != 4 &&
                i != 7 &&
                !std::isdigit(
                    static_cast<unsigned char>(
                        fecha[i]
                    )
                )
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
            mes > 12
        ) {
            return false;
        }

        const bool bisiesto =
            anio % 4 == 0 &&
            (
                anio % 100 != 0 ||
                anio % 400 == 0
            );

        const int diasMes[12] = {
            31,
            bisiesto ? 29 : 28,
            31,
            30,
            31,
            30,
            31,
            31,
            30,
            31,
            30,
            31
        };

        return dia >= 1 &&
               dia <= diasMes[mes - 1];
    }

    std::string fechaActual() {

        std::time_t tiempo = std::time(nullptr);
        std::tm fecha{};

#ifdef _WIN32

        if (localtime_s(&fecha, &tiempo) != 0) {
            throw std::runtime_error(
                "No se pudo obtener la fecha actual."
            );
        }

#else

        if (localtime_r(&tiempo, &fecha) == nullptr) {
            throw std::runtime_error(
                "No se pudo obtener la fecha actual."
            );
        }

#endif

        char resultado[11];

        if (
            std::strftime(
                resultado,
                sizeof(resultado),
                "%Y-%m-%d",
                &fecha
            ) == 0
        ) {
            throw std::runtime_error(
                "No se pudo formatear la fecha actual."
            );
        }

        return resultado;
    }

    bool fechaNacimientoValida(
        const std::string& fecha
    ) {

        return fechaISO(fecha) &&
               fecha <= fechaActual();
    }


    // ==================================================
    // VALIDACION DEL CORREO
    // ==================================================

    bool correoValido(
        const std::string& correo
    ) {

        if (
            vacio(correo) ||
            !longitudValida(correo, 254)
        ) {
            return false;
        }

        if (
            correo.find_first_of(" \t\n\r") !=
            std::string::npos
        ) {
            return false;
        }

        const auto arroba = correo.find('@');

        if (
            arroba == std::string::npos ||
            arroba == 0 ||
            arroba == correo.size() - 1
        ) {
            return false;
        }

        if (
            correo.find('@', arroba + 1) !=
            std::string::npos
        ) {
            return false;
        }

        const auto punto =
            correo.find('.', arroba + 1);

        return punto != std::string::npos &&
               punto > arroba + 1 &&
               punto < correo.size() - 1;
    }


    // ==================================================
    // NORMALIZACION DE DATOS
    // ==================================================

    DatosEstudiante normalizarDatos(
        const DatosEstudiante& datos
    ) {

        DatosEstudiante resultado = datos;

        resultado.rut =
            ValidadorRut::normalizar(datos.rut);

        resultado.nombres =
            recortar(datos.nombres);

        resultado.apellidoPaterno =
            recortar(datos.apellidoPaterno);

        resultado.apellidoMaterno =
            limpiarOpcional(datos.apellidoMaterno);

        resultado.fechaNacimiento =
            recortar(datos.fechaNacimiento);

        resultado.genero =
            limpiarOpcional(datos.genero);

        resultado.correoInstitucional =
            recortar(datos.correoInstitucional);

        resultado.telefono =
            limpiarOpcional(datos.telefono);

        return resultado;
    }


    // ==================================================
    // VALIDACION DE DATOS DEL ESTUDIANTE
    // ==================================================

    bool datosValidos(
        const DatosEstudiante& datos
    ) {

        if (
            !ValidadorRut::validar(datos.rut) ||
            !longitudValida(datos.rut, 10)
        ) {
            return false;
        }

        if (
            vacio(datos.nombres) ||
            !longitudValida(datos.nombres, 100)
        ) {
            return false;
        }

        if (
            vacio(datos.apellidoPaterno) ||
            !longitudValida(
                datos.apellidoPaterno,
                50
            )
        ) {
            return false;
        }

        if (
            !opcionalValido(
                datos.apellidoMaterno,
                50
            )
        ) {
            return false;
        }

        if (
            !fechaNacimientoValida(
                datos.fechaNacimiento
            )
        ) {
            return false;
        }

        if (
            !opcionalValido(
                datos.genero,
                30
            )
        ) {
            return false;
        }

        if (
            !correoValido(
                datos.correoInstitucional
            )
        ) {
            return false;
        }

        if (
            !opcionalValido(
                datos.telefono,
                20
            )
        ) {
            return false;
        }

        return true;
    }

}


// ==================================================
// CONSTRUCTORES
// ==================================================

GestorEstudiantes::GestorEstudiantes()
    : repositorio_(
        std::make_shared<RepositorioEstudiantes>()
    ) {
}

GestorEstudiantes::GestorEstudiantes(
    std::shared_ptr<RepositorioEstudiantes> repositorio
) : repositorio_(std::move(repositorio)) {

    if (!repositorio_) {

        throw std::invalid_argument(
            "Repositorio de estudiantes requerido."
        );
    }
}


// ==================================================
// VERIFICAR EXISTENCIA DE RUT
// ==================================================

bool GestorEstudiantes::existeRut(
    const std::string& rut
) const {

    return repositorio_->existeRut(
        ValidadorRut::normalizar(rut)
    );
}


// ==================================================
// VERIFICAR EXISTENCIA DE CORREO
// ==================================================

bool GestorEstudiantes::existeCorreo(
    const std::string& correo,
    const std::string& rutExcluir
) const {

    return repositorio_->existeCorreo(
        recortar(correo),
        ValidadorRut::normalizar(rutExcluir)
    );
}


// ==================================================
// REGISTRAR ESTUDIANTE
// ==================================================

bool GestorEstudiantes::registrarEstudiante(
    const DatosEstudiante& datos
) {

    if (!ValidadorRut::validar(datos.rut)) {
        return false;
    }

    DatosEstudiante normalizados =
        normalizarDatos(datos);

    if (!datosValidos(normalizados)) {
        return false;
    }

    if (existeRut(normalizados.rut)) {
        return false;
    }

    if (
        existeCorreo(
            normalizados.correoInstitucional
        )
    ) {
        return false;
    }

    // Todo estudiante nuevo se registra activo.
    normalizados.estado = true;

    Estudiante estudiante(normalizados);

    return repositorio_->insertar(estudiante);
}


// ==================================================
// OBTENER ESTUDIANTE POR RUT
// ==================================================

std::optional<Estudiante>
GestorEstudiantes::obtenerEstudiante(
    const std::string& rut
) const {

    if (!ValidadorRut::validar(rut)) {
        return std::nullopt;
    }

    return repositorio_->obtenerPorRut(
        ValidadorRut::normalizar(rut)
    );
}


// ==================================================
// BUSQUEDA GENERAL
// ==================================================

std::vector<Estudiante>
GestorEstudiantes::buscarEstudiantes(
    const std::string& criterio
) const {

    return repositorio_->buscarGeneral(
        recortar(criterio)
    );
}


// ==================================================
// BUSQUEDA AVANZADA
// ==================================================

std::vector<Estudiante>
GestorEstudiantes::buscarEstudiantes(
    const FiltrosEstudiante& filtros,
    std::size_t pagina
) const {

    if (pagina < 1 || pagina > 100000) {

        throw std::invalid_argument(
            "Pagina fuera de rango."
        );
    }

    FiltrosEstudiante normalizados = filtros;

    normalizados.rut =
        recortar(filtros.rut);

    normalizados.nombres =
        recortar(filtros.nombres);

    normalizados.apellidoPaterno =
        recortar(filtros.apellidoPaterno);

    normalizados.apellidoMaterno =
        recortar(filtros.apellidoMaterno);

    normalizados.estado =
        recortar(filtros.estado);

    normalizados.carrera =
        recortar(filtros.carrera);

    if (
        !normalizados.estado.empty() &&
        normalizados.estado != "Activo" &&
        normalizados.estado != "Inactivo"
    ) {

        throw std::invalid_argument(
            "Filtro de estado invalido."
        );
    }

    return repositorio_->buscarAvanzada(
        normalizados,
        pagina
    );
}


// ==================================================
// EDITAR ESTUDIANTE
// ==================================================

bool GestorEstudiantes::editarEstudiante(
    const std::string& rut,
    const DatosEstudiante& nuevosDatos
) {

    if (!ValidadorRut::validar(rut)) {
        return false;
    }

    const std::string rutNormalizado =
        ValidadorRut::normalizar(rut);

    DatosEstudiante datos =
        normalizarDatos(nuevosDatos);

    // Impedir la modificacion del RUT.

    if (datos.rut != rutNormalizado) {
        return false;
    }

    if (!datosValidos(datos)) {
        return false;
    }

    auto estudiante =
        repositorio_->obtenerPorRut(
            rutNormalizado
        );

    if (!estudiante.has_value()) {
        return false;
    }

    if (
        existeCorreo(
            datos.correoInstitucional,
            rutNormalizado
        )
    ) {
        return false;
    }

    // Mantener el estado actual del estudiante.

    datos.estado =
        estudiante->obtenerEstado();

    return repositorio_->actualizar(
        rutNormalizado,
        datos
    );
}


// ==================================================
// CAMBIAR ESTADO
// ==================================================

bool GestorEstudiantes::cambiarEstado(
    const std::string& rut,
    bool nuevoEstado,
    const std::string& motivo,
    const std::string& idUsuarioResponsable
) {

    if (!ValidadorRut::validar(rut)) {
        return false;
    }

    const std::string motivoLimpio =
        recortar(motivo);

    if (
        vacio(motivoLimpio) ||
        !longitudValida(motivoLimpio, 500)
    ) {
        return false;
    }

    if (
        !identificadorValido(
            idUsuarioResponsable
        )
    ) {
        return false;
    }

    return repositorio_->cambiarEstado(
        ValidadorRut::normalizar(rut),
        nuevoEstado,
        motivoLimpio,
        idUsuarioResponsable
    );
}


// ==================================================
// CONSULTAR HISTORIAL
// ==================================================

std::vector<HistorialEstado>
GestorEstudiantes::consultarHistorial(
    const std::string& rut
) const {

    if (!ValidadorRut::validar(rut)) {

        throw std::invalid_argument(
            "RUT del estudiante invalido."
        );
    }

    return repositorio_->historial(
        ValidadorRut::normalizar(rut)
    );
}