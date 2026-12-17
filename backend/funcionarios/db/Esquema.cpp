#include "db/Esquema.h"

#include <vector>

#include "config/Entorno.h"
#include "dominio/Permisos.h"
#include "seguridad/Hasher.h"
#include "util/Registro.h"
#include "util/Texto.h"

namespace {

// En orden de dependencias.
const std::vector<std::string> TABLAS = {
    R"SQL(CREATE TABLE IF NOT EXISTS usuario (
    id_usuario              VARCHAR(15)  PRIMARY KEY,   -- RUT del titular de la cuenta
    nombre_usuario          VARCHAR(100) NOT NULL,
    contrasena              VARCHAR(255) NOT NULL,
    correo_institucional    VARCHAR(100) NOT NULL,
    estado                  VARCHAR(20)  NOT NULL DEFAULT 'Activo',
    debe_cambiar_contrasena BOOLEAN      NOT NULL DEFAULT FALSE,  -- AC-36
    motivo_inhabilitacion   VARCHAR(255)                          -- AC-38
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS rol (
    id_rol SERIAL      PRIMARY KEY,
    nombre VARCHAR(50) NOT NULL,
    estado VARCHAR(20) NOT NULL DEFAULT 'Activo'
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS usuario_rol (
    id_usuario VARCHAR(15) NOT NULL REFERENCES usuario (id_usuario) ON UPDATE CASCADE,
    id_rol     INT         NOT NULL REFERENCES rol (id_rol),
    PRIMARY KEY (id_usuario, id_rol)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS permiso (
    id_permiso SERIAL       PRIMARY KEY,
    codigo     VARCHAR(60)  NOT NULL UNIQUE,   -- p. ej. 'usuarios:crear'
    nombre     VARCHAR(150) NOT NULL,
    modulo     VARCHAR(50)  NOT NULL,
    estado     VARCHAR(20)  NOT NULL DEFAULT 'Activo'
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS rol_permiso (
    id_rol     INT NOT NULL REFERENCES rol (id_rol) ON DELETE CASCADE,
    id_permiso INT NOT NULL REFERENCES permiso (id_permiso) ON DELETE CASCADE,
    PRIMARY KEY (id_rol, id_permiso)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS recuperacion_contrasena (
    id_recuperacion SERIAL      PRIMARY KEY,
    id_usuario      VARCHAR(15) NOT NULL REFERENCES usuario (id_usuario)
                                ON UPDATE CASCADE ON DELETE CASCADE,
    token_hash      CHAR(64)    NOT NULL UNIQUE,
    fecha_creacion  TIMESTAMPTZ NOT NULL DEFAULT CURRENT_TIMESTAMP,
    fecha_expiracion TIMESTAMPTZ NOT NULL,
    fecha_uso       TIMESTAMPTZ
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS facultad (
    id_facultad SERIAL       PRIMARY KEY,
    nombre      VARCHAR(150) NOT NULL UNIQUE,
    estado      VARCHAR(20)  NOT NULL DEFAULT 'Activo'
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS funcionario (
    rut                  VARCHAR(15)  PRIMARY KEY,
    id_usuario           VARCHAR(15)  NOT NULL REFERENCES usuario (id_usuario) ON UPDATE CASCADE,
    nombres              VARCHAR(100) NOT NULL,
    apellido_paterno     VARCHAR(50)  NOT NULL,
    apellido_materno     VARCHAR(50),
    fecha_nacimiento     DATE,
    correo_institucional VARCHAR(100),
    correo_personal      VARCHAR(100),
    telefono             VARCHAR(20),
    fecha_ingreso        DATE         NOT NULL DEFAULT CURRENT_DATE,
    estado               VARCHAR(20)  NOT NULL DEFAULT 'Activo'
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS estudiante (
    rut                  VARCHAR(15)  PRIMARY KEY,
    id_usuario           VARCHAR(15)  NOT NULL REFERENCES usuario (id_usuario) ON UPDATE CASCADE,
    nombres              VARCHAR(100) NOT NULL,
    apellido_paterno     VARCHAR(50)  NOT NULL,
    apellido_materno     VARCHAR(50),
    fecha_nacimiento     DATE,
    correo_institucional VARCHAR(100),
    correo_personal      VARCHAR(100),
    telefono             VARCHAR(20),
    estado               VARCHAR(20)  NOT NULL DEFAULT 'Activo'
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS carrera (
    id_carrera         SERIAL       PRIMARY KEY,
    id_facultad        INT          NOT NULL REFERENCES facultad (id_facultad),
    rut_jefe_carrera   VARCHAR(15)  REFERENCES funcionario (rut) ON UPDATE CASCADE,
    nombre             VARCHAR(150) NOT NULL,
    duracion_semestres INT          NOT NULL CHECK (duracion_semestres > 0),
    estado             VARCHAR(20)  NOT NULL DEFAULT 'Activo',
    UNIQUE (id_facultad, nombre)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS malla_curricular (
    id_malla         SERIAL       PRIMARY KEY,
    id_carrera       INT          NOT NULL REFERENCES carrera (id_carrera),
    nombre           VARCHAR(150) NOT NULL,
    anio_vigencia    INT          NOT NULL,
    fecha_aprobacion DATE,
    estado           VARCHAR(20)  NOT NULL DEFAULT 'Activo'
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS ramo (
    id_ramo         VARCHAR(20)  PRIMARY KEY,   -- código del ramo, p. ej. 'INF-101'
    nombre          VARCHAR(150) NOT NULL,
    creditos        INT          NOT NULL CHECK (creditos > 0),
    horas_teoricas  INT          NOT NULL DEFAULT 0 CHECK (horas_teoricas >= 0),
    horas_practicas INT          NOT NULL DEFAULT 0 CHECK (horas_practicas >= 0),
    estado          VARCHAR(20)  NOT NULL DEFAULT 'Activo'
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS detalle_malla (
    id_detalle_malla SERIAL      PRIMARY KEY,
    id_malla         INT         NOT NULL REFERENCES malla_curricular (id_malla) ON DELETE CASCADE,
    id_ramo          VARCHAR(20) NOT NULL REFERENCES ramo (id_ramo) ON UPDATE CASCADE,
    numero_semestre  INT         NOT NULL CHECK (numero_semestre > 0),
    tipo_ramo        VARCHAR(30) NOT NULL DEFAULT 'Obligatorio',
    estado           VARCHAR(20) NOT NULL DEFAULT 'Activo',
    UNIQUE (id_malla, id_ramo)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS prerrequisito (
    id_detalle_malla         INT NOT NULL REFERENCES detalle_malla (id_detalle_malla) ON DELETE CASCADE,
    id_detalle_prerrequisito INT NOT NULL REFERENCES detalle_malla (id_detalle_malla) ON DELETE CASCADE,
    PRIMARY KEY (id_detalle_malla, id_detalle_prerrequisito),
    CHECK (id_detalle_malla <> id_detalle_prerrequisito)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS estudiante_carrera (
    rut_estudiante VARCHAR(15) NOT NULL REFERENCES estudiante (rut) ON UPDATE CASCADE,
    id_carrera     INT         NOT NULL REFERENCES carrera (id_carrera),
    id_malla       INT         REFERENCES malla_curricular (id_malla),
    fecha_ingreso  DATE        NOT NULL DEFAULT CURRENT_DATE,
    fecha_termino  DATE,
    estado         VARCHAR(20) NOT NULL DEFAULT 'Activo',
    PRIMARY KEY (rut_estudiante, id_carrera),
    CHECK (fecha_termino IS NULL OR fecha_termino >= fecha_ingreso)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS curso (
    id_curso     SERIAL      PRIMARY KEY,
    id_ramo      VARCHAR(20) NOT NULL REFERENCES ramo (id_ramo) ON UPDATE CASCADE,
    rut_docente  VARCHAR(15) NOT NULL REFERENCES funcionario (rut) ON UPDATE CASCADE,
    paralelo     VARCHAR(10) NOT NULL DEFAULT '1',
    anio         INT         NOT NULL,
    semestre     INT         NOT NULL CHECK (semestre IN (1, 2)),
    fecha_inicio DATE,
    fecha_fin    DATE,
    estado       VARCHAR(20) NOT NULL DEFAULT 'Activo',
    UNIQUE (id_ramo, anio, semestre, paralelo),
    CHECK (fecha_fin IS NULL OR fecha_inicio IS NULL OR fecha_fin >= fecha_inicio)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS libro_asistencia (
    id_libro_asistencia SERIAL      PRIMARY KEY,
    id_curso            INT         NOT NULL UNIQUE REFERENCES curso (id_curso) ON DELETE CASCADE,
    fecha_creacion      DATE        NOT NULL DEFAULT CURRENT_DATE,
    estado              VARCHAR(20) NOT NULL DEFAULT 'Abierto' CHECK (estado IN ('Abierto', 'Cerrado'))
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS clase (
    id_clase            SERIAL      PRIMARY KEY,
    id_libro_asistencia INT         NOT NULL REFERENCES libro_asistencia (id_libro_asistencia) ON DELETE CASCADE,
    fecha_clase         DATE        NOT NULL,
    hora_inicio         TIME        NOT NULL,
    hora_fin            TIME        NOT NULL,
    estado              VARCHAR(20) NOT NULL DEFAULT 'Abierta' CHECK (estado IN ('Abierta', 'Cerrada')),
    CHECK (hora_fin > hora_inicio)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS inscripcion_curso (
    id_inscripcion     SERIAL       PRIMARY KEY,
    rut_estudiante     VARCHAR(15)  NOT NULL REFERENCES estudiante (rut) ON UPDATE CASCADE,
    id_curso           INT          NOT NULL REFERENCES curso (id_curso),
    fecha_inscripcion  DATE         NOT NULL DEFAULT CURRENT_DATE,
    estado_inscripcion VARCHAR(20)  NOT NULL DEFAULT 'Inscrito'
        CHECK (estado_inscripcion IN ('Inscrito', 'Retirado', 'Aprobado', 'Reprobado')),
    nota_final         NUMERIC(2,1) CHECK (nota_final BETWEEN 1.0 AND 7.0),
    fecha_retiro       DATE,
    UNIQUE (rut_estudiante, id_curso)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS asistencia (
    id_asistencia     SERIAL      PRIMARY KEY,
    id_clase          INT         NOT NULL REFERENCES clase (id_clase) ON DELETE CASCADE,
    id_inscripcion    INT         NOT NULL REFERENCES inscripcion_curso (id_inscripcion) ON DELETE CASCADE,
    estado_asistencia VARCHAR(20) NOT NULL
        CHECK (estado_asistencia IN ('Presente', 'Ausente', 'Atrasado', 'Justificado')),
    fecha_registro    TIMESTAMP   NOT NULL DEFAULT CURRENT_TIMESTAMP,
    UNIQUE (id_clase, id_inscripcion)
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS evaluacion (
    id_evaluacion    SERIAL       PRIMARY KEY,
    id_curso         INT          NOT NULL REFERENCES curso (id_curso) ON DELETE CASCADE,
    rut_creador      VARCHAR(15)  NOT NULL REFERENCES funcionario (rut) ON UPDATE CASCADE,
    nombre           VARCHAR(150) NOT NULL,
    tipo_evaluacion  VARCHAR(50)  NOT NULL,
    fecha_evaluacion DATE,
    ponderacion      NUMERIC(5,2) NOT NULL CHECK (ponderacion > 0 AND ponderacion <= 100),
    estado           VARCHAR(20)  NOT NULL DEFAULT 'Programada'
        CHECK (estado IN ('Programada', 'Realizada', 'Anulada'))
))SQL",
    R"SQL(CREATE TABLE IF NOT EXISTS calificacion (
    id_calificacion SERIAL       PRIMARY KEY,
    id_evaluacion   INT          NOT NULL REFERENCES evaluacion (id_evaluacion) ON DELETE CASCADE,
    id_inscripcion  INT          NOT NULL REFERENCES inscripcion_curso (id_inscripcion) ON DELETE CASCADE,
    nota            NUMERIC(2,1) NOT NULL CHECK (nota BETWEEN 1.0 AND 7.0),
    fecha_registro  TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    UNIQUE (id_evaluacion, id_inscripcion)
))SQL",
};

const std::vector<std::string> MIGRACIONES = {
    R"SQL(ALTER TABLE usuario ADD COLUMN IF NOT EXISTS debe_cambiar_contrasena BOOLEAN NOT NULL DEFAULT FALSE)SQL",
    R"SQL(ALTER TABLE usuario ADD COLUMN IF NOT EXISTS motivo_inhabilitacion VARCHAR(255))SQL",
    R"SQL(ALTER TABLE usuario ADD COLUMN IF NOT EXISTS nombre_usuario VARCHAR(100))SQL",
    R"SQL(WITH candidatos AS (
    SELECT id_usuario,
           split_part(COALESCE(correo_institucional, ''), '@', 1) AS base,
           ROW_NUMBER() OVER (
               PARTITION BY LOWER(split_part(COALESCE(correo_institucional, ''), '@', 1))
               ORDER BY id_usuario
           ) AS orden
    FROM usuario
    WHERE nombre_usuario IS NULL
)
UPDATE usuario u
SET nombre_usuario = CASE
    WHEN c.orden = 1 AND c.base <> ''
         AND NOT EXISTS (SELECT 1 FROM usuario o WHERE LOWER(o.nombre_usuario) = LOWER(c.base))
    THEN c.base
    ELSE u.id_usuario
END
FROM candidatos c
WHERE c.id_usuario = u.id_usuario)SQL",
    R"SQL(ALTER TABLE usuario ALTER COLUMN nombre_usuario SET NOT NULL)SQL",
    R"SQL(DO $$ BEGIN
    IF 
    EXISTS (SELECT 1 FROM information_schema.columns
            WHERE table_schema = current_schema()
              AND table_name = 'rol' AND column_name = 'nombre_rol')
 THEN
        ALTER TABLE rol RENAME COLUMN nombre_rol TO nombre;
    END IF;
END $$)SQL",
    R"SQL(ALTER TABLE rol ADD COLUMN IF NOT EXISTS estado VARCHAR(20) NOT NULL DEFAULT 'Activo')SQL",
    R"SQL(ALTER TABLE funcionario ADD COLUMN IF NOT EXISTS id_usuario VARCHAR(15))SQL",
    R"SQL(ALTER TABLE funcionario ADD COLUMN IF NOT EXISTS fecha_nacimiento DATE)SQL",
    R"SQL(ALTER TABLE funcionario ADD COLUMN IF NOT EXISTS correo_institucional VARCHAR(100))SQL",
    R"SQL(ALTER TABLE funcionario ADD COLUMN IF NOT EXISTS correo_personal VARCHAR(100))SQL",
    R"SQL(ALTER TABLE funcionario ADD COLUMN IF NOT EXISTS telefono VARCHAR(20))SQL",
    R"SQL(ALTER TABLE funcionario ADD COLUMN IF NOT EXISTS fecha_ingreso DATE NOT NULL DEFAULT CURRENT_DATE)SQL",
    R"SQL(ALTER TABLE funcionario ADD COLUMN IF NOT EXISTS estado VARCHAR(20) NOT NULL DEFAULT 'Activo')SQL",
    R"SQL(UPDATE funcionario f
SET id_usuario = f.rut,
    correo_institucional = COALESCE(f.correo_institucional, u.correo_institucional)
FROM usuario u
WHERE f.id_usuario IS NULL AND u.id_usuario = f.rut)SQL",
    R"SQL(DO $$ BEGIN
    IF NOT EXISTS (SELECT 1 FROM pg_constraint WHERE conname = 'funcionario_id_usuario_fkey') THEN
        ALTER TABLE funcionario ADD CONSTRAINT funcionario_id_usuario_fkey
            FOREIGN KEY (id_usuario) REFERENCES usuario (id_usuario) ON UPDATE CASCADE;
    END IF;
    IF EXISTS (SELECT 1 FROM pg_constraint WHERE conname = 'funcionario_rut_fkey') THEN
        ALTER TABLE funcionario DROP CONSTRAINT funcionario_rut_fkey;
    END IF;
END $$)SQL",
    R"SQL(ALTER TABLE funcionario ALTER COLUMN id_usuario SET NOT NULL)SQL",
    R"SQL(DO $$ BEGIN
    IF 
    EXISTS (SELECT 1 FROM information_schema.columns
            WHERE table_schema = current_schema()
              AND table_name = 'usuario' AND column_name = 'nombres')
 THEN
        INSERT INTO estudiante (rut, id_usuario, nombres, apellido_paterno, apellido_materno,
                                correo_institucional, estado)
        SELECT u.id_usuario, u.id_usuario,
               COALESCE(NULLIF(TRIM(u.nombres), ''), 'Sin nombre'),
               COALESCE(NULLIF(TRIM(u.apellido_paterno), ''), '-'),
               NULLIF(TRIM(u.apellido_materno), ''),
               u.correo_institucional, COALESCE(u.estado, 'Activo')
        FROM usuario u
        WHERE EXISTS (SELECT 1 FROM usuario_rol ur JOIN rol r ON r.id_rol = ur.id_rol
                      WHERE ur.id_usuario = u.id_usuario AND LOWER(r.nombre) = 'estudiante')
          AND NOT EXISTS (SELECT 1 FROM estudiante e WHERE e.id_usuario = u.id_usuario OR e.rut = u.id_usuario)
          AND NOT EXISTS (SELECT 1 FROM funcionario f WHERE f.id_usuario = u.id_usuario OR f.rut = u.id_usuario);

        INSERT INTO funcionario (rut, id_usuario, nombres, apellido_paterno, apellido_materno,
                                 correo_institucional, estado)
        SELECT u.id_usuario, u.id_usuario,
               COALESCE(NULLIF(TRIM(u.nombres), ''), 'Sin nombre'),
               COALESCE(NULLIF(TRIM(u.apellido_paterno), ''), '-'),
               NULLIF(TRIM(u.apellido_materno), ''),
               u.correo_institucional, COALESCE(u.estado, 'Activo')
        FROM usuario u
        WHERE NOT EXISTS (SELECT 1 FROM estudiante e WHERE e.id_usuario = u.id_usuario OR e.rut = u.id_usuario)
          AND NOT EXISTS (SELECT 1 FROM funcionario f WHERE f.id_usuario = u.id_usuario OR f.rut = u.id_usuario);

        UPDATE funcionario f
        SET nombres = COALESCE(NULLIF(TRIM(f.nombres), ''), u.nombres, 'Sin nombre'),
            apellido_paterno = COALESCE(NULLIF(TRIM(f.apellido_paterno), ''), u.apellido_paterno, '-'),
            apellido_materno = COALESCE(f.apellido_materno, NULLIF(TRIM(u.apellido_materno), ''))
        FROM usuario u
        WHERE u.id_usuario = f.id_usuario;

        ALTER TABLE usuario
            DROP COLUMN nombres,
            DROP COLUMN apellido_paterno,
            DROP COLUMN apellido_materno;
    END IF;
END $$)SQL",
    R"SQL(ALTER TABLE funcionario ALTER COLUMN nombres SET NOT NULL)SQL",
    R"SQL(ALTER TABLE funcionario ALTER COLUMN apellido_paterno SET NOT NULL)SQL",
};

const std::vector<std::string> INDICES = {
    R"SQL(CREATE UNIQUE INDEX IF NOT EXISTS usuario_correo_institucional_unico ON usuario (LOWER(correo_institucional)))SQL",
    R"SQL(CREATE UNIQUE INDEX IF NOT EXISTS usuario_nombre_usuario_unico ON usuario (LOWER(nombre_usuario)))SQL",
    R"SQL(CREATE UNIQUE INDEX IF NOT EXISTS rol_nombre_unico ON rol (LOWER(nombre)))SQL",
    R"SQL(CREATE INDEX IF NOT EXISTS recuperacion_contrasena_id_usuario_idx ON recuperacion_contrasena (id_usuario))SQL",
    R"SQL(CREATE UNIQUE INDEX IF NOT EXISTS funcionario_id_usuario_unico ON funcionario (id_usuario))SQL",
    R"SQL(CREATE UNIQUE INDEX IF NOT EXISTS estudiante_id_usuario_unico ON estudiante (id_usuario))SQL",
    R"SQL(CREATE INDEX IF NOT EXISTS curso_rut_docente_idx ON curso (rut_docente))SQL",
    R"SQL(CREATE INDEX IF NOT EXISTS inscripcion_curso_id_curso_idx ON inscripcion_curso (id_curso))SQL",
    R"SQL(CREATE INDEX IF NOT EXISTS clase_id_libro_idx ON clase (id_libro_asistencia))SQL",
    R"SQL(CREATE INDEX IF NOT EXISTS evaluacion_id_curso_idx ON evaluacion (id_curso))SQL",
};

}  // namespace

void Esquema::ejecutar(const std::string& sql) const {
    try {
        auto conexion = db_.conectar();
        pqxx::work transaccion(conexion);
        transaccion.exec(sql);
        transaccion.commit();
    } catch (const std::exception& error) {
        std::string resumen = Texto::colapsarEspacios(sql).substr(0, 160);
        Registro::error("ERROR AL APLICAR ESQUEMA:", resumen + " -> " + error.what());
    }
}

void Esquema::sembrarRoles() const {
    for (const auto& [idRol, nombre] : CatalogoPermisos::idRoles()) {
        try {
            auto conexion = db_.conectar();
            pqxx::work transaccion(conexion);
            transaccion.exec("INSERT INTO rol (id_rol, nombre) VALUES ($1, $2) ON CONFLICT DO NOTHING",
                             pqxx::params{idRol, nombre});
            transaccion.commit();
        } catch (const std::exception& error) {
            Registro::error("ERROR AL APLICAR ESQUEMA:", std::string("INSERT INTO rol -> ") + error.what());
        }
    }
    ejecutar("SELECT setval(pg_get_serial_sequence('rol', 'id_rol'), GREATEST((SELECT MAX(id_rol) FROM rol), 1))");
}

void Esquema::sembrarPermisos() const {
    try {
        auto conexion = db_.conectar();
        pqxx::work transaccion(conexion);
        for (const auto& [codigo, nombre] : CatalogoPermisos::permisos()) {
            pqxx::row fila = transaccion
                                 .exec(R"SQL(
                    INSERT INTO permiso (codigo, nombre, modulo)
                    VALUES ($1, $2, $3)
                    ON CONFLICT (codigo) DO UPDATE
                        SET nombre = EXCLUDED.nombre, modulo = EXCLUDED.modulo
                    RETURNING id_permiso, (xmax = 0) AS insertado
                )SQL",
                                       pqxx::params{codigo, nombre, CatalogoPermisos::moduloDe(codigo)})
                                 .one_row();
            if (!fila["insertado"].as<bool>()) continue;

            std::vector<std::string> roles;
            for (const auto& [rol, codigos] : CatalogoPermisos::rolPermisos())
                if (codigos.count(codigo)) roles.push_back(std::to_string(*CatalogoPermisos::idRol(rol)));
            transaccion.exec(R"SQL(
                INSERT INTO rol_permiso (id_rol, id_permiso)
                SELECT id_rol, $1 FROM rol WHERE id_rol = ANY($2::int[])
                ON CONFLICT DO NOTHING
            )SQL",
                             pqxx::params{fila["id_permiso"].as<int>(), "{" + Texto::unir(roles, ",") + "}"});
        }
        transaccion.commit();
    } catch (const std::exception& error) {
        Registro::error("ERROR AL SEMBRAR PERMISOS:", error.what());
    }
}

void Esquema::sembrarAdminInicial() const {
    try {
        auto conexion = db_.conectar();
        pqxx::work transaccion(conexion);
        auto total = transaccion.exec("SELECT COUNT(*) FROM usuario").one_row()[0].as<long long>();
        if (total > 0) return;

        const std::string rut = Entorno::obtener("ADMIN_RUT", "11111111-1");
        const std::string correo = Entorno::obtener("ADMIN_CORREO", "admin@academia.cl");
        const std::string contrasena = Entorno::obtener("ADMIN_PASSWORD", "Admin2026!");
        const std::string nombres = Entorno::obtener("ADMIN_NOMBRES", "Administrador");
        const std::string apellido = Entorno::obtener("ADMIN_APELLIDO", "Sistema");

        std::string nombreUsuario = Texto::minusculas(Texto::recortar(correo.substr(0, correo.find('@'))));
        if (nombreUsuario.empty()) nombreUsuario = "admin";
        const std::string hash = Hasher::hash(contrasena);

        transaccion.exec(R"SQL(
            INSERT INTO usuario (id_usuario, nombre_usuario, correo_institucional, contrasena, estado, debe_cambiar_contrasena)
            VALUES ($1, $2, $3, $4, 'Activo', FALSE)
            ON CONFLICT DO NOTHING
        )SQL",
                         pqxx::params{rut, nombreUsuario, correo, hash});

        transaccion.exec(R"SQL(
            INSERT INTO usuario_rol (id_usuario, id_rol)
            VALUES ($1, 1)
            ON CONFLICT DO NOTHING
        )SQL",
                         pqxx::params{rut});

        transaccion.exec(R"SQL(
            INSERT INTO funcionario (rut, id_usuario, nombres, apellido_paterno, correo_institucional, fecha_ingreso)
            VALUES ($1, $1, $2, $3, $4, CURRENT_DATE)
            ON CONFLICT DO NOTHING
        )SQL",
                         pqxx::params{rut, nombres, apellido, correo});

        transaccion.commit();
        Registro::info("Administrador inicial creado -> Usuario: " + correo + " | RUT: " + rut);
    } catch (const std::exception& error) {
        Registro::error("ERROR AL SEMBRAR ADMIN INICIAL:", error.what());
    }
}

void Esquema::aplicarMigraciones() const {
    ejecutar("CREATE SCHEMA IF NOT EXISTS seguridad");
    for (const auto* lista : {&TABLAS, &MIGRACIONES, &INDICES})
        for (const auto& sql : *lista) ejecutar(sql);
    sembrarRoles();
    sembrarPermisos();
    sembrarAdminInicial();
}
