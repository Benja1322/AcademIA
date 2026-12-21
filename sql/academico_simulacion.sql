-- ==================================================
-- AcademIA - Permiso de simulacion curricular
-- ==================================================
--
-- Base de datos: academia_pruebas. Esquema: academia.
-- Ejecutar en pgAdmin 4 > Query Tool > Open File > F5.
--
-- Es idempotente: puede ejecutarse mas de una vez.
-- Solo agrega el permiso simulacion:ver y sus asignaciones
-- iniciales a Estudiante, Jefe de Carrera y Administrador.
--
-- Si no se ejecuta, AcademIA funciona igual que antes y la
-- simulacion queda deshabilitada (responde 403).

BEGIN;

DO $$
BEGIN

    IF to_regclass('academia.permiso') IS NULL
       OR to_regclass('academia.rol_permiso') IS NULL THEN
        RAISE EXCEPTION
            'No existe el esquema academia. Verifica la base de datos seleccionada.';
    END IF;

    IF (
        SELECT COUNT(*)
        FROM academia.rol
        WHERE (id_rol, nombre) IN (
            (1, 'Estudiante'),
            (3, 'Jefe de Carrera'),
            (4, 'Administrador')
        )
    ) <> 3 THEN
        RAISE EXCEPTION
            'Los identificadores de los roles no son los esperados.';
    END IF;

END;
$$;


-- Las asignaciones iniciales se crean junto con el permiso.
-- Al repetir la migracion no se vuelven a agregar las que se
-- hayan quitado despues desde "Roles y permisos".

WITH nuevo AS (
    INSERT INTO academia.permiso (codigo, nombre, descripcion)
    VALUES (
        'simulacion:ver',
        'Simular avance curricular',
        'Permite proyectar asignaturas futuras y semestres restantes.'
    )
    ON CONFLICT (codigo) DO NOTHING
    RETURNING id_permiso
)
INSERT INTO academia.rol_permiso (id_rol, id_permiso)
SELECT r.id_rol, nuevo.id_permiso
FROM nuevo
CROSS JOIN academia.rol r
WHERE r.id_rol IN (1, 3, 4);

COMMIT;


-- Comprobacion: la primera vez debe devolver tres filas.

SELECT r.nombre AS rol, p.codigo
FROM academia.rol_permiso rp
JOIN academia.rol r ON r.id_rol = rp.id_rol
JOIN academia.permiso p ON p.id_permiso = rp.id_permiso
WHERE p.codigo = 'simulacion:ver'
ORDER BY r.id_rol;
