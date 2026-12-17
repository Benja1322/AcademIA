-- Ejecutar en DBAcademiaUltimate (PostgreSQL 18). No borra datos existentes.
-- AC-48: asignación estudiante -> carrera -> plan.
-- AC-57: malla de un plan por semestre.
-- AC-53 reutiliza public.ramo; AC-47 reutiliza estudiante.estado e historial_estado_estudiante.
BEGIN;
CREATE TABLE IF NOT EXISTS public.plan_estudios (
    id_plan VARCHAR(50) PRIMARY KEY,
    id_carrera VARCHAR(100) NOT NULL REFERENCES public.carrera(id_carrera),
    nombre_plan VARCHAR(150) NOT NULL,
    anio_plan INTEGER NOT NULL CHECK (anio_plan BETWEEN 1900 AND 2200),
    vigente BOOLEAN NOT NULL DEFAULT TRUE
);
-- Claves compuestas para garantizar que el estudiante pertenezca a la carrera del plan.
CREATE UNIQUE INDEX IF NOT EXISTS ux_plan_estudios_id_carrera
    ON public.plan_estudios (id_plan, id_carrera);
CREATE UNIQUE INDEX IF NOT EXISTS ux_estudiante_rut_carrera
    ON public.estudiante (rut, id_carrera);

CREATE TABLE IF NOT EXISTS public.plan_asignatura (
    id_plan VARCHAR(50) NOT NULL REFERENCES public.plan_estudios(id_plan) ON DELETE RESTRICT,
    id_ramo VARCHAR(100) NOT NULL REFERENCES public.ramo(id_ramo) ON DELETE RESTRICT,
    semestre INTEGER NOT NULL CHECK (semestre BETWEEN 1 AND 20),
    PRIMARY KEY (id_plan, id_ramo)
);
CREATE INDEX IF NOT EXISTS idx_plan_asignatura_semestre
    ON public.plan_asignatura (id_plan, semestre);

CREATE TABLE IF NOT EXISTS public.estudiante_plan (
    rut VARCHAR(10) PRIMARY KEY,
    id_plan VARCHAR(50) NOT NULL,
    id_carrera VARCHAR(100) NOT NULL,
    fecha_asignacion TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    CONSTRAINT fk_ep_estudiante_carrera
        FOREIGN KEY (rut, id_carrera) REFERENCES public.estudiante(rut, id_carrera)
        DEFERRABLE INITIALLY DEFERRED,
    CONSTRAINT fk_ep_plan_carrera
        FOREIGN KEY (id_plan, id_carrera) REFERENCES public.plan_estudios(id_plan, id_carrera)
        DEFERRABLE INITIALLY DEFERRED
);
COMMIT;

-- La asociación de ramos a planes (AC-55) todavía no tiene interfaz/API en esta entrega.
-- El archivo de DATOS DE DEMOSTRACIÓN opcional permite visualizar una malla de ejemplo.
