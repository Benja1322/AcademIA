#include "generativo/ClienteLLM.hpp"

#include <curl/curl.h>

#include <algorithm>
#include <chrono>
#include <thread>

namespace {

using Reloj = std::chrono::steady_clock;
using Milisegundos = std::chrono::milliseconds;

constexpr std::size_t MAX_RESPUESTA_BYTES = 1024 * 1024;

struct LiberadorCurl {

    void operator()(CURL* curl) const noexcept { curl_easy_cleanup(curl); }

};

struct LiberadorCabeceras {

    void operator()(curl_slist* lista) const noexcept { curl_slist_free_all(lista); }

};

using CurlPtr = std::unique_ptr<CURL, LiberadorCurl>;
using CabecerasPtr = std::unique_ptr<curl_slist, LiberadorCabeceras>;

struct RespuestaLLM {

    CURLcode resultado = CURLE_OK;
    long codigo = 0;
    long esperaSegundos = 0;
    std::string cuerpo;

    bool transitoria() const {

        // Un tiempo agotado no se repite: ya consumio el total disponible.
        if (resultado != CURLE_OK) {
            return resultado == CURLE_COULDNT_CONNECT ||
                   resultado == CURLE_COULDNT_RESOLVE_HOST ||
                   resultado == CURLE_GOT_NOTHING ||
                   resultado == CURLE_RECV_ERROR ||
                   resultado == CURLE_SEND_ERROR;
        }

        return codigo == 408 || codigo == 429 || codigo >= 500;

    }

};

std::size_t recibir(char* datos, std::size_t tamano, std::size_t cantidad, void* destino) noexcept {

    auto* cuerpo = static_cast<std::string*>(destino);

    const std::size_t bytes = tamano * cantidad;

    if (bytes > MAX_RESPUESTA_BYTES - cuerpo->size()) {
        return 0;
    }

    try {
        cuerpo->append(datos, bytes);
    } catch (...) {
        return 0;
    }

    return bytes;

}

void agregarCabecera(CabecerasPtr& lista, const std::string& valor) {

    curl_slist* nueva = curl_slist_append(lista.get(), valor.c_str());

    if (nueva == nullptr) {
        throw ErrorLLM("No fue posible crear las cabeceras HTTP.");
    }

    lista.release();
    lista.reset(nueva);

}

template <typename T>
void configurar(CURL* curl, CURLoption opcion, T valor) {

    if (curl_easy_setopt(curl, opcion, valor) != CURLE_OK) {
        throw ErrorLLM("No fue posible configurar el cliente HTTP.");
    }

}

RespuestaLLM enviar(const SolicitudLLM& solicitud, const std::string& cuerpo, long disponibleMs) {

    CurlPtr curl(curl_easy_init());

    if (!curl) {
        throw ErrorLLM("No fue posible inicializar el cliente HTTP.");
    }

    CabecerasPtr cabeceras;

    agregarCabecera(cabeceras, "Content-Type: application/json");
    agregarCabecera(cabeceras, "Accept: application/json");

    for (const auto& cabecera : solicitud.cabeceras) {
        agregarCabecera(cabeceras, cabecera);
    }

    RespuestaLLM respuesta;

    CURL* c = curl.get();

    configurar(c, CURLOPT_URL, solicitud.url.c_str());
    configurar(c, CURLOPT_HTTPHEADER, cabeceras.get());
    configurar(c, CURLOPT_POST, 1L);
    configurar(c, CURLOPT_POSTFIELDS, cuerpo.c_str());
    configurar(c, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(cuerpo.size()));
    configurar(c, CURLOPT_TIMEOUT_MS, disponibleMs);
    configurar(c, CURLOPT_CONNECTTIMEOUT_MS, std::min(disponibleMs, 5000L));
    configurar(c, CURLOPT_NOSIGNAL, 1L);
    configurar(c, CURLOPT_WRITEFUNCTION, &recibir);
    configurar(c, CURLOPT_WRITEDATA, &respuesta.cuerpo);

    // Sin redirecciones: la clave solo viaja a la direccion configurada.
    configurar(c, CURLOPT_FOLLOWLOCATION, 0L);

#ifdef _WIN32
    // Usar tambien los certificados raiz de Windows. Si la version de CURL
    // no lo admite, conserva los suyos; la verificacion nunca se desactiva.
    curl_easy_setopt(c, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));
#endif

    respuesta.resultado = curl_easy_perform(c);

    if (respuesta.resultado == CURLE_OK) {

        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &respuesta.codigo);

        curl_off_t espera = 0;

        if (curl_easy_getinfo(c, CURLINFO_RETRY_AFTER, &espera) == CURLE_OK) {
            respuesta.esperaSegundos = static_cast<long>(std::min<curl_off_t>(espera, 3600));
        }

    }

    return respuesta;

}

}

ClienteLLM::ClienteLLM(const ConfiguracionLLM& configuracion)
    : configuracion(configuracion), proveedor(ProveedorLLM::crear(configuracion)) {

    configuracion.validar();

}

std::string ClienteLLM::generar(const PeticionLLM& peticion) const {

    const auto limite = Reloj::now() + Milisegundos(configuracion.timeoutMs);

    const auto restante = [&limite] {
        return static_cast<long>(
            std::chrono::duration_cast<Milisegundos>(limite - Reloj::now()).count()
        );
    };

    const SolicitudLLM solicitud = proveedor->construir(peticion);
    const std::string cuerpo = solicitud.cuerpo.dump();

    RespuestaLLM respuesta;

    for (int intento = 0;; ++intento) {

        respuesta = enviar(solicitud, cuerpo, std::max(restante(), 1L));

        if (!respuesta.transitoria() || intento >= configuracion.reintentos) {
            break;
        }

        // Espera creciente, o la que indique el proveedor si alcanza el tiempo.
        const long espera = std::max(500L << intento, respuesta.esperaSegundos * 1000L);

        if (espera + 1000L > restante()) {
            break;
        }

        std::this_thread::sleep_for(Milisegundos(espera));

    }

    if (respuesta.resultado != CURLE_OK) {
        throw ErrorLLM(
            std::string("Sin respuesta del proveedor: ") + curl_easy_strerror(respuesta.resultado)
        );
    }

    if (respuesta.codigo != 200) {
        throw ErrorLLM("El proveedor respondio HTTP " + std::to_string(respuesta.codigo) + ".");
    }

    try {

        return proveedor->extraerTexto(nlohmann::json::parse(respuesta.cuerpo));

    } catch (const nlohmann::json::exception&) {

        throw ErrorLLM("El proveedor devolvio una respuesta con formato inesperado.");

    }

}
