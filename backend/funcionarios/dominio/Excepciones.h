#pragma once

#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "util/Registro.h"

// Errores de negocio. No conocen HTTP: http/Api.cpp responde con el codigoHttp() de cada clase.
class ErrorDeNegocio : public std::runtime_error {
public:
    explicit ErrorDeNegocio(const std::string& mensaje) : std::runtime_error(mensaje) {}
    virtual int codigoHttp() const { return 400; }
    std::string mensaje() const { return what(); }

    // Ejecuta `funcion` dejando pasar los errores de negocio. Cualquier otra excepción (por
    // ejemplo de la BD) se registra en consola y se reemplaza por `error`, sin mostrar el detalle.
    template <class Error, class Funcion>
    static auto traducir(const Error& error, const std::string& contexto, Funcion&& funcion) -> decltype(funcion()) {
        try {
            return funcion();
        } catch (const ErrorDeNegocio&) {
            throw;
        } catch (const std::exception& causa) {
            Registro::error(contexto, causa.what());
            throw error;
        }
    }
};

class OperacionNoPermitida : public ErrorDeNegocio {
public:
    explicit OperacionNoPermitida(const std::string& mensaje) : ErrorDeNegocio(mensaje) {}
    int codigoHttp() const override { return 400; }
};

class NoAutenticado : public ErrorDeNegocio {
public:
    explicit NoAutenticado(const std::string& mensaje = "Debes iniciar sesión para acceder a este recurso.")
        : ErrorDeNegocio(mensaje) {}
    int codigoHttp() const override { return 401; }
};

class AccesoDenegado : public ErrorDeNegocio {
public:
    explicit AccesoDenegado(const std::string& mensaje = "Acceso denegado.") : ErrorDeNegocio(mensaje) {}
    int codigoHttp() const override { return 403; }
};

class NoEncontrado : public ErrorDeNegocio {
public:
    explicit NoEncontrado(const std::string& mensaje = "Recurso no encontrado.") : ErrorDeNegocio(mensaje) {}
    int codigoHttp() const override { return 404; }
};

class Conflicto : public ErrorDeNegocio {
public:
    explicit Conflicto(const std::string& mensaje) : ErrorDeNegocio(mensaje) {}
    int codigoHttp() const override { return 409; }
};

class DatosInvalidos : public ErrorDeNegocio {
public:
    explicit DatosInvalidos(const std::string& mensaje = "Datos inválidos.") : ErrorDeNegocio(mensaje) {}
    int codigoHttp() const override { return 422; }
};

class ErrorInterno : public ErrorDeNegocio {
public:
    explicit ErrorInterno(const std::string& mensaje = "Error interno del servidor.") : ErrorDeNegocio(mensaje) {}
    int codigoHttp() const override { return 500; }
};

class CredencialesInvalidas : public NoAutenticado {
public:
    CredencialesInvalidas() : NoAutenticado("Credenciales incorrectas") {}
};

class CuentaInhabilitada : public AccesoDenegado {
public:
    CuentaInhabilitada() : AccesoDenegado("Tu cuenta está inhabilitada. Contacta a un administrador.") {}
};

class ContrasenaIncorrecta : public OperacionNoPermitida {
public:
    // 400 y no 401: el token es válido, lo incorrecto es la contraseña escrita.
    ContrasenaIncorrecta() : OperacionNoPermitida("La contraseña actual no es correcta.") {}
};

class EnlaceInvalido : public OperacionNoPermitida {
public:
    EnlaceInvalido() : OperacionNoPermitida("El enlace no es válido o ya expiró. Solicita uno nuevo.") {}
};

class UsuarioDuplicado : public Conflicto {
public:
    enum class Campo { Rut, Correo, NombreUsuario };

    explicit UsuarioDuplicado(Campo campo = Campo::Rut) : Conflicto(mensajePara(campo)), campo_(campo) {}
    Campo campo() const { return campo_; }

private:
    static std::string mensajePara(Campo campo) {
        switch (campo) {
            case Campo::Correo: return "Ese correo institucional ya está registrado por otro usuario.";
            case Campo::NombreUsuario:
                return "Ya existe otro usuario con ese nombre de usuario (parte del correo antes de @).";
            case Campo::Rut: break;
        }
        return "Ya existe un usuario registrado con ese RUT.";
    }

    Campo campo_;
};

class UsuarioVinculado : public Conflicto {
public:
    UsuarioVinculado()
        : Conflicto("No se puede eliminar: el usuario tiene otros datos vinculados. "
                    "Puedes inhabilitarlo con el botón Estado.") {}
};

// Errores de validación del cuerpo de la petición (respuesta 422 con la lista de campos).
class ErrorValidacion : public std::runtime_error {
public:
    struct Detalle {
        std::string campo;
        std::string mensaje;
    };

    explicit ErrorValidacion(std::vector<Detalle> detalles)
        : std::runtime_error(detalles.empty() ? "Datos inválidos." : detalles.front().mensaje),
          detalles_(std::move(detalles)) {}
    const std::vector<Detalle>& detalles() const { return detalles_; }

private:
    std::vector<Detalle> detalles_;
};

// Lo lanzan las Validaciones; CuerpoJson lo convierte en un error del campo.
class ValorInvalido : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};
