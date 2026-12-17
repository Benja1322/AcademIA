#pragma once

#include <cstddef>
#include <string>

struct Correo {
    std::string destinatario;
    std::string asunto;
    std::string cuerpo;
};

// SMTP con libcurl. Sin SMTP_HOST el correo no se envía: se imprime en la consola.
// Variables: SMTP_HOST, SMTP_PORT (587), SMTP_USUARIO, SMTP_CONTRASENA, SMTP_REMITENTE, SMTP_SSL.
class CorreoService {
public:
    CorreoService();

    bool configurado() const { return !host_.empty(); }
    void enviar(const Correo& correo) const;
    // No bloquea la respuesta HTTP; si falla, solo queda en el registro.
    static void enviarEnSegundoPlano(Correo correo);

private:
    struct Carga {
        std::string datos;
        std::size_t enviado = 0;
    };

    static std::size_t leerCarga(char* destino, std::size_t tamano, std::size_t cantidad, void* carga);
    static std::string fechaRfc2822();
    std::string mensajeMime(const Correo& correo) const;

    std::string host_;
    int puerto_;
    std::string usuario_;
    std::string contrasena_;
    std::string remitente_;
    bool usarSsl_;
};
