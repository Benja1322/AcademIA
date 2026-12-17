-- Ejecute SOLO una vez en DBAcademiaUltimate (Query Tool en pgAdmin).
-- Guarda desde ahora cambios de estado; no reconstruye el pasado ni notas/ramos.
CREATE TABLE IF NOT EXISTS public.historial_estado_estudiante (
    id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    rut_estudiante VARCHAR(10) NOT NULL REFERENCES public.estudiante(rut),
    estado_anterior VARCHAR(100) NOT NULL,
    estado_nuevo VARCHAR(100) NOT NULL,
    motivo TEXT NOT NULL,
    usuario_responsable VARCHAR(100) NOT NULL,
    fecha_cambio TIMESTAMPTZ NOT NULL DEFAULT now()
);
CREATE INDEX IF NOT EXISTS idx_historial_estado_estudiante_rut_fecha
    ON public.historial_estado_estudiante (rut_estudiante, fecha_cambio DESC);
