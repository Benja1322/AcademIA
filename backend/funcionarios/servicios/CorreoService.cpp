#include "servicios/CorreoService.h"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <stdexcept>
#include <thread>

#include <curl/curl.h>

#include "config/Entorno.h"
#include "seguridad/Cripto.h"
#include "util/Registro.h"
#include "util/Texto.h"

CorreoService::CorreoService()
    : host_(Texto::recortar(Entorno::obtener("SMTP_HOST"))),
      puerto_(Entorno::obtenerEntero("SMTP_PORT", 587)),
      usuario_(Texto::recortar(Entorno::obtener("SMTP_USUARIO"))),
      contrasena_(Entorno::obtener("SMTP_CONTRASENA")),
      remitente_(Texto::recortar(Entorno::obtener("SMTP_REMITENTE"))),
      usarSsl_(false) {
    if (remitente_.empty()) remitente_ = usuario_.empty() ? "no-responder@academia.cl" : usuario_;
    std::string ssl = Texto::minusculas(Texto::recortar(Entorno::obtener("SMTP_SSL")));
    usarSsl_ = ssl == "1" || ssl == "true" || ssl == "si" || ssl == "sí";
}

std::size_t CorreoService::leerCarga(char* destino, std::size_t tamano, std::size_t cantidad, void* carga) {
    auto* pendiente = static_cast<Carga*>(carga);
    std::size_t disponible = std::min(tamano * cantidad, pendiente->datos.size() - pendiente->enviado);
    std::memcpy(destino, pendiente->datos.data() + pendiente->enviado, disponible);
    pendiente->enviado += disponible;
    return disponible;
}

std::string CorreoService::fechaRfc2822() {
    std::time_t ahora = std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &ahora);
#else
    gmtime_r(&ahora, &utc);
#endif
    char buffer[64];
    std::strftime(buffer, sizeof(buffer), "%a, %d %b %Y %H:%M:%S +0000", &utc);
    return buffer;
}

std::string CorreoService::mensajeMime(const Correo& correo) const {
    std::string mensaje = "Date: " + fechaRfc2822() + "\r\nFrom: " + remitente_ + "\r\nTo: " + correo.destinatario +
                          "\r\nSubject: =?UTF-8?B?" + Cripto::base64(correo.asunto) +
                          "?=\r\nMIME-Version: 1.0\r\nContent-Type: text/plain; charset=utf-8\r\n"
                          "Content-Transfer-Encoding: 8bit\r\n\r\n";
    for (char c : correo.cuerpo) mensaje += c == '\n' ? std::string("\r\n") : std::string(1, c);
    return mensaje;
}

void CorreoService::enviar(const Correo& correo) const {
    if (!configurado()) {
        std::string linea(70, '=');
        Registro::info(linea + "\n[CORREO NO ENVIADO: falta SMTP_HOST en .env, modo desarrollo]\nPara: " +
                       correo.destinatario + "\nAsunto: " + correo.asunto + "\n\n" + correo.cuerpo + "\n" + linea);
        return;
    }

    Carga carga{mensajeMime(correo)};
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("No se pudo iniciar libcurl");
    std::string url = (usarSsl_ ? "smtps://" : "smtp://") + host_ + ":" + std::to_string(puerto_);
    curl_slist* destinatarios = curl_slist_append(nullptr, ("<" + correo.destinatario + ">").c_str());

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    if (!usarSsl_) curl_easy_setopt(curl, CURLOPT_USE_SSL, static_cast<long>(CURLUSESSL_ALL));  // STARTTLS
    curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));
    if (!usuario_.empty()) {
        curl_easy_setopt(curl, CURLOPT_USERNAME, usuario_.c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, contrasena_.c_str());
    }
    std::string desde = "<" + remitente_ + ">";
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, desde.c_str());
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, destinatarios);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, &CorreoService::leerCarga);
    curl_easy_setopt(curl, CURLOPT_READDATA, &carga);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);

    CURLcode resultado = curl_easy_perform(curl);
    curl_slist_free_all(destinatarios);
    curl_easy_cleanup(curl);
    if (resultado != CURLE_OK) throw std::runtime_error(std::string("SMTP: ") + curl_easy_strerror(resultado));
}

void CorreoService::enviarEnSegundoPlano(Correo correo) {
    std::thread([correo = std::move(correo)] {
        try {
            CorreoService().enviar(correo);
        } catch (const std::exception& error) {
            Registro::error("ERROR AL ENVIAR CORREO a " + correo.destinatario + ":", error.what());
        }
    }).detach();
}
