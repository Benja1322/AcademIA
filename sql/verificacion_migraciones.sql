-- ==================================================
-- AcademIA - Verificacion de academico_rbac.sql y academico_simulacion.sql
-- ==================================================
--
-- SOLO LECTURA: no crea, modifica ni elimina nada.
-- Se puede ejecutar antes y despues de las migraciones, las veces que sea.
-- Ejecutar en pgAdmin 4 > Query Tool > Open File > F5 (base academia_pruebas).
-- Cada consulta muestra una tabla de resultados; revisar la columna "estado".


-- 1. Estado general de las dos migraciones.

SELECT
    'academico_rbac.sql' AS migracion,
    CASE
        WHEN EXISTS (SELECT 1 FROM academia.permiso WHERE codigo = 'roles:gestionar')
         AND to_regclass('academia.auditoria_rol_permiso') IS NOT NULL
            THEN 'APLICADA'
        WHEN EXISTS (SELECT 1 FROM academia.permiso WHERE codigo = 'roles:gestionar')
          OR to_regclass('academia.auditoria_rol_permiso') IS NOT NULL
            THEN 'INCOMPLETA: volver a ejecutar academico_rbac.sql'
        ELSE 'PENDIENTE'
    END AS estado
UNION ALL
SELECT
    'academico_simulacion.sql',
    CASE
        WHEN EXISTS (SELECT 1 FROM academia.permiso WHERE codigo = 'simulacion:ver')
            THEN 'APLICADA'
        ELSE 'PENDIENTE'
    END;


-- 2. Quien tiene los permisos nuevos.
-- Esperado tras migrar: roles:gestionar -> Administrador;
-- simulacion:ver -> Estudiante, Jefe de Carrera y Administrador
-- (salvo cambios hechos despues desde "Roles y permisos").

SELECT
    p.codigo,
    COALESCE(string_agg(r.nombre, ', ' ORDER BY r.id_rol), '(ningun rol)') AS roles
FROM academia.permiso p
LEFT JOIN academia.rol_permiso rp ON rp.id_permiso = p.id_permiso
LEFT JOIN academia.rol r ON r.id_rol = rp.id_rol
WHERE p.codigo IN ('roles:gestionar', 'simulacion:ver')
GROUP BY p.codigo
ORDER BY p.codigo;


-- 3. El Administrador conserva roles:gestionar (sin el no puede editar la matriz).

SELECT
    CASE
        WHEN NOT EXISTS (SELECT 1 FROM academia.permiso WHERE codigo = 'roles:gestionar')
            THEN 'NO APLICA (migracion pendiente)'
        WHEN EXISTS (
            SELECT 1
            FROM academia.rol_permiso rp
            JOIN academia.permiso p ON p.id_permiso = rp.id_permiso
            WHERE rp.id_rol = 4 AND p.codigo = 'roles:gestionar'
        )
            THEN 'OK'
        ELSE 'ERROR: el Administrador no tiene roles:gestionar'
    END AS estado_administrador;


-- 4. Asignacion previa que debe seguir intacta (predicciones:generar).

SELECT
    r.nombre AS rol,
    'predicciones:generar' AS permiso
FROM academia.rol_permiso rp
JOIN academia.rol r ON r.id_rol = rp.id_rol
JOIN academia.permiso p ON p.id_permiso = rp.id_permiso
WHERE p.codigo = 'predicciones:generar'
ORDER BY r.id_rol;


-- 5. Tabla de auditoria: estructura e indices.

SELECT
    to_regclass('academia.auditoria_rol_permiso') IS NOT NULL AS tabla_existe,
    (SELECT COUNT(*) FROM pg_indexes
      WHERE schemaname = 'academia'
        AND tablename = 'auditoria_rol_permiso') AS indices,
    (SELECT COUNT(*) FROM pg_constraint
      WHERE conrelid = to_regclass('academia.auditoria_rol_permiso')
        AND contype IN ('p', 'f', 'c')) AS restricciones;
-- Esperado tras migrar: true, 3 (clave primaria + 2), 4 (clave primaria,
-- 2 claves foraneas y la comprobacion de "accion"). Antes: false, 0, 0.


-- 6. Ultimos cambios registrados (vacio si nadie ha editado permisos).
-- Se consulta con to_regclass para no fallar si la tabla no existe.

SELECT
    COALESCE(
        (xpath('/row/c/text()',
            query_to_xml(
                'SELECT COUNT(*) AS c FROM academia.auditoria_rol_permiso',
                false, true, '')))[1]::text,
        'tabla inexistente'
    ) AS cambios_registrados
WHERE to_regclass('academia.auditoria_rol_permiso') IS NOT NULL
UNION ALL
SELECT 'tabla inexistente'
WHERE to_regclass('academia.auditoria_rol_permiso') IS NULL;


-- 7. Datos que usa la simulacion con oferta por periodo.
-- Sin un periodo futuro, la simulacion supone que todo se dicta.

SELECT
    p.id_periodo,
    p.fecha_inicio,
    p.semestre,
    COUNT(c.id_curso) FILTER (WHERE c.estado) AS cursos_abiertos
FROM academia.periodo_academico p
LEFT JOIN academia.curso c ON c.id_periodo = p.id_periodo
WHERE p.fecha_inicio > CURRENT_DATE
GROUP BY p.id_periodo
ORDER BY p.fecha_inicio, p.semestre
LIMIT 3;


-- 8. Estudiantes activos sin malla: total y atribuibles a cada carrera
-- (los que cursan alguna asignatura de sus mallas). Debe coincidir con
-- el indicador "sin malla asignada" del panel de cada Jefe de Carrera.

WITH sin_malla AS (
    SELECT e.rut
    FROM academia.estudiante e
    WHERE e.estado
      AND NOT EXISTS (
          SELECT 1 FROM academia.estudiante_malla em
          WHERE em.rut_estudiante = e.rut
      )
)
SELECT
    'Institucion' AS alcance,
    COUNT(*) AS estudiantes_sin_malla
FROM sin_malla
UNION ALL
SELECT
    k.nombre,
    COUNT(DISTINCT s.rut)
FROM academia.carrera k
LEFT JOIN academia.malla_curricular m ON m.id_carrera = k.id_carrera
LEFT JOIN academia.ramo_malla rm ON rm.id_malla = m.id_malla
LEFT JOIN academia.curso c ON c.id_asignatura = rm.id_asignatura
LEFT JOIN academia.inscripcion_academica i ON i.id_curso = c.id_curso
LEFT JOIN sin_malla s ON s.rut = i.rut_estudiante
GROUP BY k.id_carrera, k.nombre;
