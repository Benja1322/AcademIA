#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "dominio/Excepciones.h"

// Lee el cuerpo campo por campo y junta todos los errores; verificar() los lanza juntos.
// Los mensajes en inglés son los mismos del backend Python, que el frontend ya espera.
class CuerpoJson {
public:
    using Validador = std::function<std::string(const std::string&)>;
    using ValidadorOpcional = std::function<std::optional<std::string>(const std::optional<std::string>&)>;

    // Solo lanza de inmediato si el JSON está mal formado.
    CuerpoJson(const std::string& cuerpo, const std::string& tipoContenido);

    std::string texto(const std::string& campo, const Validador& validador = nullptr,
                      std::optional<std::size_t> largoMaximo = std::nullopt);
    std::string textoConDefecto(const std::string& campo, const std::string& porDefecto,
                                const Validador& validador = nullptr);
    std::optional<std::string> textoOpcional(const std::string& campo, const ValidadorOpcional& validador = nullptr);
    int entero(const std::string& campo, std::optional<int> porDefecto = std::nullopt);
    std::vector<std::string> listaTextos(const std::string& campo);
    std::string literal(const std::string& campo, const std::vector<std::string>& opciones);
    std::optional<std::string> fecha(const std::string& campo, const ValidadorOpcional& validador = nullptr);

    // Para reglas que dependen de varios campos.
    void error(const std::string& campo, const std::string& mensaje);
    bool sinErrores() const { return errores_.empty(); }
    void verificar() const;

private:
    const nlohmann::json* valor(const std::string& campo, bool obligatorio);
    bool aplicar(const std::string& campo, const std::function<void()>& validacion);

    nlohmann::json datos_;
    bool esObjeto_ = false;
    bool vacio_ = false;
    std::vector<ErrorValidacion::Detalle> errores_;
};
