-- ==================================================
-- AcademIA - Revertir academico_rbac.sql y academico_simulacion.sql
-- ==================================================
--
-- SOLO para deshacer esas dos migraciones. No es parte de la instalacion.
-- Ejecutar en pgAdmin 4 > Query Tool > Open File > F5.
--
-- Quita los permisos roles:gestionar y simulacion:ver y sus asignaciones.
-- Los demas permisos quedan como esten: los cambios hechos desde la pantalla
-- "Roles y permisos" no se deshacen (quedan listados en la auditoria).

BEGIN;

DELETE FROM academia.rol_permiso
WHERE id_permiso IN (
    SELECT id_permiso
    FROM academia.permiso
    WHERE codigo IN ('roles:gestionar', 'simulacion:ver')
);

DELETE FROM academia.permiso
WHERE codigo IN ('roles:gestionar', 'simulacion:ver');

COMMIT;

-- Opcional: elimina para siempre el historial de cambios de permisos.
-- La tabla no afecta a la version anterior de AcademIA si se conserva.
--
-- DROP TABLE academia.auditoria_rol_permiso;


-- Comprobacion: debe devolver 0.

SELECT COUNT(*) AS permisos_restantes
FROM academia.permiso
WHERE codigo IN ('roles:gestionar', 'simulacion:ver');
