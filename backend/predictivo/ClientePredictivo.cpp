#include "predictivo/ClientePredictivo.hpp"

#include "config/Entorno.h"

#include <curl/curl.h>

#include <memory>
#include <limits>
#include <cstddef>


namespace {

    constexpr std::size_t MAX_RESPUESTA_BYTES =
        1024 * 1024;


    // Liberacion automatica del recurso CURL.
    struct LiberadorCurl {

        void operator()(CURL* curl) const noexcept {

            if (curl != nullptr) {
                curl_easy_cleanup(curl);
            }

        }

    };


    // Liberacion automatica de las cabeceras HTTP.
    struct LiberadorCabeceras {

        void operator()(
            curl_slist* cabeceras
        ) const noexcept {

            if (cabeceras != nullptr) {
                curl_slist_free_all(cabeceras);
            }

        }

    };


    using CurlPtr =
        std::unique_ptr<CURL, LiberadorCurl>;

    using CabecerasPtr =
        std::unique_ptr<
            curl_slist,
            LiberadorCabeceras
        >;


    // Recibir el contenido de la respuesta HTTP.
    std::size_t recibirRespuesta(
        char* contenido,
        std::size_t tamano,
        std::size_t cantidad,
        void* destino
    ) noexcept {

        if (destino == nullptr) {
            return 0;
        }

        if (
            cantidad != 0 &&
            tamano >
                std::numeric_limits<std::size_t>::max()
                / cantidad
        ) {
            return 0;
        }

        const std::size_t bytes =
            tamano * cantidad;

        auto* respuesta =
            static_cast<std::string*>(destino);

        if (
            respuesta->size() > MAX_RESPUESTA_BYTES ||
            bytes >
                MAX_RESPUESTA_BYTES - respuesta->size()
        ) {
            return 0;
        }

        try {

            respuesta->append(
                contenido,
                bytes
            );

        } catch (...) {

            return 0;

        }

        return bytes;

    }


    // Agregar una cabecera HTTP de forma segura.
    void agregarCabecera(
        CabecerasPtr& cabeceras,
        const std::string& valor
    ) {

        curl_slist* nuevaLista =
            curl_slist_append(
                cabeceras.get(),
                valor.c_str()
            );

        if (nuevaLista == nullptr) {

            throw ErrorClientePredictivo(
                "No fue posible crear las cabeceras HTTP."
            );

        }

        cabeceras.release();

        cabeceras.reset(nuevaLista);

    }


    // Configurar una opcion de CURL.
    template <typename T>
    void configurarCurl(
        CURL* curl,
        CURLoption opcion,
        T valor
    ) {

        const CURLcode resultado =
            curl_easy_setopt(
                curl,
                opcion,
                valor
            );

        if (resultado != CURLE_OK) {

            throw ErrorClientePredictivo(
                "No fue posible configurar el cliente HTTP."
            );

        }

    }


    // Verificar el formato de la clave interna.
    bool claveValida(
        const std::string& clave
    ) {

        if (clave.size() != 64) {
            return false;
        }

        for (const char caracter : clave) {

            const bool numero =
                caracter >= '0' &&
                caracter <= '9';

            const bool hexadecimal =
                caracter >= 'a' &&
                caracter <= 'f';

            if (!numero && !hexadecimal) {
                return false;
            }

        }

        return true;

    }

}


// ==================================================
// CONSTRUCTOR
// ==================================================

ClientePredictivo::ClientePredictivo()

    : urlBase(
        Entorno::obtener(
            "ACADEMIA_IA_URL",
            "http://127.0.0.1:8000"
        )
    ),

    claveApi(
        Entorno::obtener(
            "ACADEMIA_IA_API_KEY"
        )
    ),

    timeoutMs(
        Entorno::obtenerEntero(
            "ACADEMIA_IA_TIMEOUT_MS",
            5000
        )
    )

{

    // Eliminar barras finales.
    while (
        !urlBase.empty() &&
        urlBase.back() == '/'
    ) {
        urlBase.pop_back();
    }


    // Restringir la comunicacion al servicio local.
    if (urlBase != "http://127.0.0.1:8000") {

        throw ErrorClientePredictivo(
            "La direccion del servicio predictivo "
            "no esta autorizada."
        );

    }


    // Validar la clave interna.
    if (!claveValida(claveApi)) {

        throw ErrorClientePredictivo(
            "La clave interna del servicio predictivo "
            "esta ausente o posee un formato incorrecto."
        );

    }


    // Validar el tiempo maximo de espera.
    if (
        timeoutMs < 1000 ||
        timeoutMs > 30000
    ) {

        throw ErrorClientePredictivo(
            "El tiempo de espera del servicio predictivo "
            "debe estar entre 1000 y 30000 milisegundos."
        );

    }

}


// ==================================================
// DISPONIBILIDAD
// ==================================================

nlohmann::json ClientePredictivo::salud() const {

    return solicitar(
        "GET",
        "/salud",
        false
    );

}


// ==================================================
// INFORMACION DEL MODELO
// ==================================================

nlohmann::json ClientePredictivo::modelo() const {

    return solicitar(
        "GET",
        "/modelo",
        true
    );

}


// ==================================================
// SOLICITAR PREDICCION
// ==================================================

nlohmann::json ClientePredictivo::predecir(
    const nlohmann::json& datos
) const {

    if (!datos.is_object()) {

        throw ErrorClientePredictivo(
            "Los datos predictivos deben ser "
            "un objeto JSON."
        );

    }

    return solicitar(
        "POST",
        "/predecir",
        true,
        &datos
    );

}


// ==================================================
// SOLICITAR RECOMENDACIONES ACADEMICAS
// ==================================================

nlohmann::json ClientePredictivo::recomendar(
    const nlohmann::json& datos
) const {

    if (!datos.is_object()) {

        throw ErrorClientePredictivo(
            "Los datos de la recomendacion deben ser "
            "un objeto JSON."
        );

    }

    return solicitar(
        "POST",
        "/recomendar",
        true,
        &datos
    );

}


// ==================================================
// COMUNICACION HTTP INTERNA
// ==================================================

nlohmann::json ClientePredictivo::solicitar(
    const std::string& metodo,
    const std::string& ruta,
    bool requiereAutenticacion,
    const nlohmann::json* datos
) const {

    const std::string url =
        urlBase + ruta;

    std::string respuesta;

    std::string cuerpoSolicitud;

    CabecerasPtr cabeceras;

    CurlPtr curl(curl_easy_init());

    if (!curl) {

        throw ErrorClientePredictivo(
            "No fue posible inicializar el cliente HTTP."
        );

    }


    // ==========================================
    // CABECERAS HTTP
    // ==========================================

    agregarCabecera(
        cabeceras,
        "Accept: application/json"
    );

    if (requiereAutenticacion) {

        agregarCabecera(
            cabeceras,
            "X-API-Key: " + claveApi
        );

    }


    // ==========================================
    // CONFIGURACION GENERAL
    // ==========================================

    configurarCurl(
        curl.get(),
        CURLOPT_URL,
        url.c_str()
    );

    configurarCurl(
        curl.get(),
        CURLOPT_TIMEOUT_MS,
        timeoutMs
    );

    configurarCurl(
        curl.get(),
        CURLOPT_CONNECTTIMEOUT_MS,
        2000L
    );

    configurarCurl(
        curl.get(),
        CURLOPT_NOSIGNAL,
        1L
    );

    // No permitir redirecciones.
    configurarCurl(
        curl.get(),
        CURLOPT_FOLLOWLOCATION,
        0L
    );

    // Evitar proxies externos.
    configurarCurl(
        curl.get(),
        CURLOPT_PROXY,
        ""
    );

    // Deshabilitar registros detallados de CURL.
    configurarCurl(
        curl.get(),
        CURLOPT_VERBOSE,
        0L
    );


    // ==========================================
    // CONFIGURACION DE LA RESPUESTA
    // ==========================================

    configurarCurl(
        curl.get(),
        CURLOPT_WRITEFUNCTION,
        &recibirRespuesta
    );

    configurarCurl(
        curl.get(),
        CURLOPT_WRITEDATA,
        &respuesta
    );


    // ==========================================
    // METODO HTTP
    // ==========================================

    if (metodo == "GET") {

        configurarCurl(
            curl.get(),
            CURLOPT_HTTPGET,
            1L
        );

    } else if (metodo == "POST") {

        if (datos == nullptr) {

            throw ErrorClientePredictivo(
                "No se proporcionaron datos predictivos."
            );

        }

        agregarCabecera(
            cabeceras,
            "Content-Type: application/json; charset=utf-8"
        );

        cuerpoSolicitud = datos->dump();

        configurarCurl(
            curl.get(),
            CURLOPT_POST,
            1L
        );

        configurarCurl(
            curl.get(),
            CURLOPT_POSTFIELDS,
            cuerpoSolicitud.c_str()
        );

        configurarCurl(
            curl.get(),
            CURLOPT_POSTFIELDSIZE_LARGE,
            static_cast<curl_off_t>(
                cuerpoSolicitud.size()
            )
        );

    } else {

        throw ErrorClientePredictivo(
            "Metodo HTTP no autorizado."
        );

    }


    configurarCurl(
        curl.get(),
        CURLOPT_HTTPHEADER,
        cabeceras.get()
    );


    // ==========================================
    // EJECUTAR SOLICITUD
    // ==========================================

    const CURLcode resultado =
        curl_easy_perform(
            curl.get()
        );

    if (resultado != CURLE_OK) {

        if (resultado == CURLE_OPERATION_TIMEDOUT) {

            throw ErrorClientePredictivo(
                "El servicio predictivo excedio "
                "el tiempo maximo de espera."
            );

        }

        if (resultado == CURLE_WRITE_ERROR) {

            throw ErrorClientePredictivo(
                "No fue posible recibir la respuesta "
                "del servicio predictivo."
            );

        }

        throw ErrorClientePredictivo(
            "No fue posible comunicarse con "
            "el servicio predictivo."
        );

    }


    // ==========================================
    // VERIFICAR CODIGO HTTP
    // ==========================================

    long codigoHttp = 0;

    if (
        curl_easy_getinfo(
            curl.get(),
            CURLINFO_RESPONSE_CODE,
            &codigoHttp
        ) != CURLE_OK
    ) {

        throw ErrorClientePredictivo(
            "No fue posible obtener el codigo HTTP."
        );

    }


    if (codigoHttp == 401 || codigoHttp == 403) {

        throw ErrorClientePredictivo(
            "El servicio predictivo rechazo "
            "la autenticacion interna."
        );

    }

    if (codigoHttp == 422) {

        throw ErrorClientePredictivo(
            "El servicio predictivo rechazo "
            "los datos academicos enviados."
        );

    }

    if (codigoHttp != 200) {

        throw ErrorClientePredictivo(
            "El servicio predictivo devolvio "
            "un codigo HTTP inesperado: " +
            std::to_string(codigoHttp)
        );

    }


    // ==========================================
    // PROCESAR RESPUESTA JSON
    // ==========================================

    try {

        nlohmann::json resultadoJson =
            nlohmann::json::parse(respuesta);

        if (!resultadoJson.is_object()) {

            throw ErrorClientePredictivo(
                "La respuesta del servicio predictivo "
                "no corresponde a un objeto JSON."
            );

        }

        return resultadoJson;

    } catch (const nlohmann::json::exception&) {

        throw ErrorClientePredictivo(
            "El servicio predictivo devolvio "
            "una respuesta JSON invalida."
        );

    }

}