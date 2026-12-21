
cmake_minimum_required(VERSION 3.20)

project(AcademIA LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()


# ==================================================
# DEPENDENCIAS
# ==================================================

find_package(PostgreSQL REQUIRED)
find_package(libpqxx CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(CURL REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(
    ARGON2
    REQUIRED
    IMPORTED_TARGET
    libargon2
)


# ==================================================
# MODULO DE FUNCIONARIOS Y SEGURIDAD
# ==================================================

file(GLOB_RECURSE FUNCIONARIOS_SRC CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/backend/funcionarios/*.cpp"
)


# ==================================================
# EJECUTABLE PRINCIPAL
# ==================================================

add_executable(servidor_estudiantes

    # Aplicacion principal

    backend/main.cpp

    # Servidor HTTP

    backend/core/ServidorHttp.cpp
    backend/api/BoostJson.cpp

    # Controladores

    backend/controladores/ControladorEstudiantesAcademico.cpp
    backend/controladores/ControladorFuncionarios.cpp
    backend/controladores/ControladorAcademicoOperativo.cpp
    backend/controladores/ControladorPredictivo.cpp
    backend/controladores/ControladorReportes.cpp
    backend/controladores/ControladorRoles.cpp
    backend/controladores/ControladorSimulacion.cpp
    backend/controladores/ControladorIndicadores.cpp
    backend/controladores/ControladorSimulacionEstudiante.cpp
    backend/controladores/ControladorPortalDocente.cpp

    # Alcance por carrera del Jefe de Carrera
    backend/seguridad_academica/AlcanceCarrera.cpp
    backend/seguridad_academica/PoliticaAlcanceCarrera.cpp

    # Base de datos

    backend/database/ConexionPostgreSQL.cpp

    # Modelos

    backend/modelos/Estudiante.cpp

    # Utilidades

    backend/util/ValidadorRut.cpp

    # Repositorios y gestores de estudiantes

    backend/repositorios/RepositorioEstudiantes.cpp
    backend/gestores/GestorEstudiantes.cpp

    # Gestion academica

    backend/academico/RepositorioAcademico.cpp
    backend/academico/GestorAcademico.cpp

    # Catalogos academicos

    backend/academico/RepositorioCatalogos.cpp
    backend/academico/GestorCatalogos.cpp

    # Periodos, cursos e inscripciones

    backend/academico/RepositorioOperativo.cpp
    backend/academico/GestorOperativo.cpp

    # Evaluaciones y calificaciones

    backend/academico/RepositorioEvaluaciones.cpp
    backend/academico/GestorEvaluaciones.cpp

    # Simulacion de duracion academica y portal docente
    backend/academico/SimuladorDuracion.cpp
    backend/academico/GestorDashboardDocente.cpp

    # Inteligencia artificial predictiva

    backend/predictivo/ClientePredictivo.cpp
    backend/predictivo/RepositorioPredictivo.cpp
    backend/predictivo/GestorPredictivo.cpp

    # IA generativa (opcional, con respaldo en reglas)
    backend/generativo/ConfiguracionLLM.cpp
    backend/generativo/ProveedorLLM.cpp
    backend/generativo/ClienteLLM.cpp
    backend/generativo/GeneradorRecomendaciones.cpp

    # Simulacion curricular y de progresion
    backend/simulacion/RepositorioSimulacion.cpp
    backend/simulacion/MotorSimulacion.cpp
    backend/simulacion/EstrategiaEscenario.cpp
    backend/simulacion/GestorSimulacion.cpp

    # Indicadores institucionales y por carrera
    backend/indicadores/RepositorioIndicadores.cpp
    backend/indicadores/GestorIndicadores.cpp

    # Reportes academicos
    backend/reportes/RepositorioReportes.cpp

    # Funcionarios y seguridad

    ${FUNCIONARIOS_SRC}
)


# ==================================================
# DIRECTORIOS DE INCLUSION
# ==================================================

target_include_directories(
    servidor_estudiantes
    PRIVATE

    ${CMAKE_SOURCE_DIR}/backend
    ${CMAKE_SOURCE_DIR}/backend/funcionarios
    ${PostgreSQL_INCLUDE_DIRS}
)


# ==================================================
# LIBRERIAS
# ==================================================

target_link_libraries(
    servidor_estudiantes
    PRIVATE

    ${PostgreSQL_LIBRARIES}
    libpqxx::pqxx
    nlohmann_json::nlohmann_json
    OpenSSL::Crypto
    CURL::libcurl
    PkgConfig::ARGON2
)


# ==================================================
# CONFIGURACION PARA WINDOWS
# ==================================================

if(WIN32)

    target_compile_definitions(
        servidor_estudiantes
        PRIVATE

        _WIN32_WINNT=0x0A00
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )

    target_link_libraries(
        servidor_estudiantes
        PRIVATE

        ws2_32
        mswsock
    )

endif()


# ==================================================
# OPCIONES DEL COMPILADOR
# ==================================================

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")

    target_compile_options(
        servidor_estudiantes
        PRIVATE

        -Wall
        -Wextra
        -Wno-missing-field-initializers
    )

endif()
