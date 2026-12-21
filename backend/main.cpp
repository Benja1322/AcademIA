
#include "core/ServidorHttp.hpp"

#include "controladores/ControladorEstudiantesAcademico.hpp"
#include "controladores/ControladorFuncionarios.hpp"
#include "controladores/ControladorAcademicoOperativo.hpp"
#include "controladores/ControladorPredictivo.hpp"
#include "controladores/ControladorReportes.hpp"
#include "controladores/ControladorRoles.hpp"
#include "controladores/ControladorSimulacion.hpp"
#include "controladores/ControladorIndicadores.hpp"
#include "controladores/ControladorSimulacionEstudiante.hpp"
#include "controladores/ControladorPortalDocente.hpp"

#include "config/Entorno.h"
#include "db/BaseDatos.h"
#include "dominio/Permisos.h"
#include "seguridad/TokenService.h"
#include "util/Registro.h"

#include "generativo/ConfiguracionLLM.hpp"
#include "seguridad_academica/PoliticaAlcanceCarrera.hpp"

#include <curl/curl.h>

#include <iostream>
#include <memory>
#include <string>
#include <stdexcept>


int main() {

    bool curlInicializado = false;

    try {

        // ==========================================
        // CONFIGURACION DEL ENTORNO
        // ==========================================

        Entorno::cargar();

        CatalogoPermisos::verificarConsistencia();

        TokenService verificarClaveJwt;


        // ==========================================
        // INICIALIZACION DE CURL
        // ==========================================

        if (
            curl_global_init(CURL_GLOBAL_DEFAULT)
            != CURLE_OK
        ) {

            throw std::runtime_error(
                "No fue posible inicializar CURL."
            );
        }

        curlInicializado = true;


        // ==========================================
        // VERIFICACION DE POSTGRESQL
        // ==========================================

        BaseDatos bd;

        {
            auto conexion = bd.conectar();

            pqxx::read_transaction tx(conexion);

            auto filas = tx.exec(
                "SELECT current_database(), "
                "current_schema(), "
                "to_regclass('academia.usuario') IS NOT NULL, "
                "to_regclass('academia.rol_permiso') IS NOT NULL"
            );

            if (
                filas.empty() ||
                filas[0][0].as<std::string>() != "academia_pruebas" ||
                filas[0][1].as<std::string>() != "academia" ||
                !filas[0][2].as<bool>() ||
                !filas[0][3].as<bool>()
            ) {

                throw std::runtime_error(
                    "Base de datos de pruebas o esquema incorrecto."
                );
            }

            tx.commit();
        }

        std::cout
            << "Conexion a PostgreSQL verificada.\n";

        std::cout
            << "Base de datos: academia_pruebas\n";

        std::cout
            << "Esquema: academia\n";

        std::cout
            << "Migraciones automaticas deshabilitadas.\n";


        // ==========================================
        // ESTADO DE LAS FUNCIONES OPCIONALES
        // ==========================================
        //
        // Solo informa: nada se crea ni se modifica aqui.

        {
            auto conexion = bd.conectar();

            pqxx::read_transaction tx(conexion);

            const auto estado = tx.exec(
                "SELECT "
                "EXISTS (SELECT 1 FROM academia.permiso "
                "WHERE codigo = 'roles:gestionar') "
                "AND to_regclass("
                "'academia.auditoria_rol_permiso') IS NOT NULL, "
                "EXISTS (SELECT 1 FROM academia.permiso "
                "WHERE codigo = 'simulacion:ver')"
            ).one_row();

            tx.commit();

            std::cout
                << "academico_rbac.sql: "
                << (estado[0].as<bool>()
                        ? "aplicada"
                        : "pendiente (edicion de permisos "
                          "deshabilitada)")
                << "\n";

            std::cout
                << "academico_simulacion.sql: "
                << (estado[1].as<bool>()
                        ? "aplicada"
                        : "pendiente (simulacion deshabilitada)")
                << "\n";
        }

        std::cout
            << ConfiguracionLLM::desdeEntorno().resumen()
            << "\n";

        std::cout
            << PoliticaAlcanceCarrera::vigente().resumen()
            << "\n";


        // ==========================================
        // CONFIGURACION DEL SERVIDOR HTTP
        // ==========================================

        const std::string host =
            Entorno::obtener(
                "API_HOST",
                "127.0.0.1"
            );

        const int puerto =
            Entorno::obtenerEntero(
                "API_PORT",
                8080
            );

        if (
            puerto < 1 ||
            puerto > 65535
        ) {

            throw std::runtime_error(
                "API_PORT fuera de rango (1-65535)."
            );
        }

        // Restringir el servidor al equipo local
        // durante las pruebas de integracion.

        if (host != "127.0.0.1") {

            throw std::runtime_error(
                "Durante las pruebas, API_HOST debe ser 127.0.0.1."
            );
        }

        ServidorHttp servidor(
            host,
            static_cast<unsigned short>(puerto)
        );


        // ==========================================
        // CONTROLADOR DE FUNCIONARIOS Y SEGURIDAD
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorFuncionarios
            >()
        );

        std::cout
            << "Controlador de funcionarios registrado.\n";


        // ==========================================
        // CONTROLADOR DE ESTUDIANTES Y CATALOGOS
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorEstudiantesAcademico
            >()
        );

        std::cout
            << "Controlador de estudiantes registrado.\n";


        // ==========================================
        // CONTROLADOR ACADEMICO OPERATIVO
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorAcademicoOperativo
            >()
        );

        std::cout
            << "Controlador academico operativo registrado.\n";


        // ==========================================
        // CONTROLADOR DE INTELIGENCIA ARTIFICIAL
        // PREDICTIVA
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorPredictivo
            >()
        );

        std::cout
            << "Controlador predictivo registrado.\n";


        // ==========================================
        // CONTROLADOR DE REPORTES ACADEMICOS
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorReportes
            >()
        );

        std::cout
            << "Controlador de reportes registrado.\n";


        // ==========================================
        // CONTROLADOR DE ROLES Y PERMISOS
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorRoles
            >()
        );

        std::cout
            << "Controlador de roles registrado.\n";


        // ==========================================
        // CONTROLADOR DE SIMULACION CURRICULAR
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorSimulacion
            >()
        );

        std::cout
            << "Controlador de simulacion registrado.\n";


        // ==========================================
        // CONTROLADOR DE INDICADORES
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorIndicadores
            >()
        );

        std::cout
            << "Controlador de indicadores registrado.\n";

        // ==========================================
        // CONTROLADOR DE SIMULACION Y PORTAL ESTUDIANTE
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorSimulacionEstudiante
            >()
        );

        std::cout
            << "Controlador de simulacion estudiantil registrado.\n";


        // ==========================================
        // CONTROLADOR DE PORTAL DOCENTE E INDICADORES
        // ==========================================

        servidor.registrarControlador(
            std::make_unique<
                ControladorPortalDocente
            >()
        );

        std::cout
            << "Controlador de portal docente registrado.\n";


        // ==========================================
        // INICIO DEL SERVIDOR
        // ==========================================

        std::cout
            << "\n==========================================\n"
            << "         AcademIA - Backend\n"
            << "==========================================\n"
            << "Servidor HTTP: http://"
            << host
            << ":"
            << puerto
            << "\n"
            << "Base de datos: academia_pruebas\n"
            << "Esquema: academia\n"
            << "Controladores registrados: 10\n"
            << "==========================================\n"
            << std::endl;

        servidor.iniciar();


        // ==========================================
        // FINALIZACION
        // ==========================================

        curl_global_cleanup();

        curlInicializado = false;

        return 0;


    } catch (const std::exception& e) {

        if (curlInicializado) {

            curl_global_cleanup();
        }

        std::cerr
            << "[Error Fatal AcademIA] "
            << e.what()
            << "\n";

        return 1;
    }
}
