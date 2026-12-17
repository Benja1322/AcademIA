#pragma once
#include <string>
#include <nlohmann/json.hpp>

class Estudiante {
private:
    int id_;
    std::string rut_;
    std::string nombre_;
    std::string apellido_;
    std::string correo_;
    std::string passwordHash_;
    // Atributos académicos integrados desde AcademIAJohanan
    std::string codigoMatricula_;
    int anioIngreso_;
    std::string estadoCurricular_; // "ACTIVO", "CONGELADO", "EGRESADO"

public:
    Estudiante() : id_(0), anioIngreso_(0), estadoCurricular_("ACTIVO") {}

    Estudiante(int id, std::string rut, std::string nombre, std::string apellido,
               std::string correo, std::string passwordHash,
               std::string codigoMatricula, int anioIngreso, std::string estadoCurricular)
        : id_(id), rut_(std::move(rut)), nombre_(std::move(nombre)),
          apellido_(std::move(apellido)), correo_(std::move(correo)),
          passwordHash_(std::move(passwordHash)),
          codigoMatricula_(std::move(codigoMatricula)),
          anioIngreso_(anioIngreso), estadoCurricular_(std::move(estadoCurricular)) {}

    int getId() const { return id_; }
    const std::string& getRut() const { return rut_; }
    const std::string& getNombre() const { return nombre_; }
    const std::string& getApellido() const { return apellido_; }
    const std::string& getCorreo() const { return correo_; }
    const std::string& getPasswordHash() const { return passwordHash_; }
    const std::string& getCodigoMatricula() const { return codigoMatricula_; }
    int getAnioIngreso() const { return anioIngreso_; }
    const std::string& getEstadoCurricular() const { return estadoCurricular_; }

    void setEstadoCurricular(const std::string& estado) { estadoCurricular_ = estado; }

    // Serialización segura (omite passwordHash)
    nlohmann::json toJson() const {
        return {
            {"id", id_},
            {"rut", rut_},
            {"nombre", nombre_},
            {"apellido", apellido_},
            {"correo", correo_},
            {"codigo_matricula", codigoMatricula_},
            {"anio_ingreso", anioIngreso_},
            {"estado_curricular", estadoCurricular_}
        };
    }
};
