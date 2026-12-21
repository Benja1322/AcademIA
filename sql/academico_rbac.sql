-- ==================================================
-- AcademIA - Matriz de roles y permisos editable
-- ==================================================
--
-- Base de datos: academia_pruebas. Esquema: academia.
-- Ejecutar en pgAdmin 4 > Query Tool > Open File > F5.
--
-- Es idempotente: puede ejecutarse mas de una vez.
-- Solo agrega datos. No modifica ni elimina las
-- asignaciones existentes de academia.rol_permiso
-- (incluida predicciones:generar para Estudiante).
--
-- Si no se ejecuta, AcademIA funciona igual que antes
-- y la edicion de permisos queda deshabilitada.

BEGIN;

DO $$
BEGIN
    IF to_regclass('academia.permiso') IS NULL
       OR to_regclass('academia.rol_permiso') IS NULL THEN
        RAISE EXCEPTION
            'No existe el esquema academia. Verifica la base de datos seleccionada.';
    END IF;

    IF NOT EXISTS (
        SELECT 1
        FROM academia.rol
        WHERE id_rol = 4
          AND nombre = 'Administrador'
    ) THEN
        RAISE EXCEPTION
            'No se encontro el rol Administrador con identificador 4.';
    END IF;
END;
$$;


-- Permiso para modificar la matriz.

INSERT INTO academia.permiso (codigo, nombre, descripcion)
VALUES (
    'roles:gestionar',
    'Modificar permisos de los roles',
    'Permite editar la matriz de roles y permisos.'
)
ON CONFLICT (codigo) DO NOTHING;


-- Solo el Administrador lo recibe.

INSERT INTO academia.rol_permiso (id_rol, id_permiso)
SELECT 4, p.id_permiso
FROM academia.permiso p
WHERE p.codigo = 'roles:gestionar'
ON CONFLICT (id_rol, id_permiso) DO NOTHING;


-- Registro de los cambios realizados en la matriz.
-- Se conserva el nombre de la cuenta porque
-- id_usuario queda nulo si la cuenta se elimina.

CREATE TABLE IF NOT EXISTS academia.auditoria_rol_permiso (
    id_auditoria    INTEGER GENERATED ALWAYS AS IDENTITY,
    fecha           TIMESTAMP WITH TIME ZONE NOT NULL DEFAULT CURRENT_TIMESTAMP,
    id_usuario      INTEGER,
    nombre_usuario  VARCHAR(100) NOT NULL,
    id_rol          INTEGER NOT NULL,
    codigo_permiso  VARCHAR(100) NOT NULL,
    accion          VARCHAR(10) NOT NULL,

    CONSTRAINT pk_auditoria_rol_permiso
        PRIMARY KEY (id_auditoria),

    CONSTRAINT ck_auditoria_rol_permiso_accion
        CHECK (accion IN ('Agregado', 'Quitado')),

    CONSTRAINT fk_auditoria_rol_permiso_usuario
        FOREIGN KEY (id_usuario)
        REFERENCES academia.usuario (id_usuario)
        ON UPDATE RESTRICT ON DELETE SET NULL,

    CONSTRAINT fk_auditoria_rol_permiso_rol
        FOREIGN KEY (id_rol)
        REFERENCES academia.rol (id_rol)
        ON UPDATE RESTRICT ON DELETE RESTRICT
);

CREATE INDEX IF NOT EXISTS idx_auditoria_rol_permiso_fecha
    ON academia.auditoria_rol_permiso (id_rol, fecha DESC);

CREATE INDEX IF NOT EXISTS idx_auditoria_rol_permiso_usuario
    ON academia.auditoria_rol_permiso (id_usuario);

COMMIT;


-- Comprobacion: debe devolver una fila con "Administrador".

SELECT r.nombre AS rol, p.codigo
FROM academia.rol_permiso rp
JOIN academia.rol r ON r.id_rol = rp.id_rol
JOIN academia.permiso p ON p.id_permiso = rp.id_permiso
WHERE p.codigo = 'roles:gestionar';
