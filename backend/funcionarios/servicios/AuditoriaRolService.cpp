#include "servicios/AuditoriaRolService.h"

#include <cctype>
#include <charconv>
#include <set>
#include <system_error>
#include <vector>

#include "dominio/Excepciones.h"

namespace {

const std::set<std::string> PARAMETROS = {
    "id_rol", "accion", "permiso", "usuario", "desde", "hasta", "limite", "desplazamiento"};

bool entero(const std::string& texto, int minimo, int maximo, int& valor) {
    const char* fin = texto.data() + texto.size();
    const auto resultado = std::from_chars(texto.data(), fin, valor);
    return resultado.ec == std::errc{} && resultado.ptr == fin && valor >= minimo && valor <= maximo;
}

// Fecha AAAA-MM-DD que existe en el calendario (2026-02-31 no),
// para que PostgreSQL nunca reciba una fecha que no pueda leer.
bool fecha(const std::string& texto) {
    if (texto.size() != 10 || texto[4] != '-' || texto[7] != '-') return false;
    int anio = 0;
    int mes = 0;
    int dia = 0;
    if (!entero(texto.substr(0, 4), 2000, 2999, anio) || !entero(texto.substr(5, 2), 1, 12, mes)) return false;
    const bool bisiesto = (anio % 4 == 0 && anio % 100 != 0) || anio % 400 == 0;
    const int dias[] = {31, bisiesto ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return entero(texto.substr(8, 2), 1, dias[mes - 1], dia);
}

bool codigoPermiso(const std::string& texto) {
    if (texto.empty() || texto.size() > 100) return false;
    for (unsigned char c : texto) {
        if (!(std::isalnum(c) || c == ':' || c == '_' || c == '-' || c == '.')) return false;
    }
    return true;
}

} // namespace

nlohmann::json AuditoriaRolService::consultar(const std::map<std::string, std::string>& parametros) const {
    std::vector<ErrorValidacion::Detalle> errores;
    FiltroAuditoriaRol filtro;
    filtro.limite = LIMITE_POR_DEFECTO;

    for (const auto& [clave, valor] : parametros) {
        if (PARAMETROS.count(clave) == 0) {
            errores.push_back({clave, "Parámetro de consulta no admitido."});
            continue;
        }
        // Un filtro vacio equivale a no filtrar.
        if (valor.empty()) continue;

        int numero = 0;

        if (clave == "id_rol") {
            if (entero(valor, 1, 1000000, numero)) filtro.idRol = numero;
            else errores.push_back({clave, "El rol debe ser un entero positivo."});
        } else if (clave == "accion") {
            if (valor == "Agregado" || valor == "Quitado") filtro.accion = valor;
            else errores.push_back({clave, "La acción debe ser Agregado o Quitado."});
        } else if (clave == "permiso") {
            if (codigoPermiso(valor)) filtro.permiso = valor;
            else errores.push_back({clave, "El código del permiso no es válido."});
        } else if (clave == "usuario") {
            if (valor.size() <= 100) filtro.usuario = valor;
            else errores.push_back({clave, "El nombre de usuario es demasiado largo."});
        } else if (clave == "desde" || clave == "hasta") {
            if (!fecha(valor)) {
                errores.push_back({clave, "La fecha debe tener el formato AAAA-MM-DD."});
            } else if (clave == "desde") {
                filtro.desde = valor;
            } else {
                filtro.hasta = valor;
            }
        } else if (clave == "limite") {
            if (entero(valor, 1, LIMITE_MAXIMO, numero)) filtro.limite = numero;
            else errores.push_back({clave, "El límite debe estar entre 1 y " + std::to_string(LIMITE_MAXIMO) + "."});
        } else if (clave == "desplazamiento") {
            if (entero(valor, 0, 1000000, numero)) filtro.desplazamiento = numero;
            else errores.push_back({clave, "El desplazamiento debe ser un entero no negativo."});
        }
    }

    if (filtro.desde && filtro.hasta && *filtro.desde > *filtro.hasta) {
        errores.push_back({"hasta", "La fecha final no puede ser anterior a la inicial."});
    }

    if (!errores.empty()) {
        throw ErrorValidacion(errores);
    }

    return ErrorDeNegocio::traducir(
        ErrorInterno("No se pudo cargar el historial de permisos."),
        "ERROR AL LEER EL HISTORIAL DE PERMISOS:",
        [&] { return repositorio_.consultar(filtro); });
}
