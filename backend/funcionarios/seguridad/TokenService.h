
#pragma once

#include <optional>
#include <string>
#include <vector>

class TokenService {

public:

    struct DatosToken {
        std::string idUsuario;
        std::string firmaContrasena;
    };

    TokenService();

    TokenService(
        std::string claveSecreta,
        int minutosExpiracion
    );

    std::string generarToken(
        const std::string& idUsuario,
        const std::vector<std::string>& roles,
        const std::string& hashContrasena
    ) const;

    std::optional<DatosToken> verificarToken(
        const std::string& token
    ) const;

    bool verificarFirmaContrasena(
        const DatosToken& datos,
        const std::string& hashContrasena
    ) const;

private:

    std::string claveSecreta_;

    int minutosExpiracion_;

    std::string generarFirmaContrasena(
        const std::string& idUsuario,
        const std::string& hashContrasena
    ) const;
};
