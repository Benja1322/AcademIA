-- AC-54: definir prerrequisitos. Requiere academico_en_curso.sql.
-- AC-45/50/51/52/55/56 reutilizan tablas ya existentes.
-- Ejecutar en DBAcademiaUltimate, PostgreSQL 18, previo respaldo.
BEGIN;
CREATE TABLE IF NOT EXISTS public.asignatura_prerrequisito (
    id_plan VARCHAR(50) NOT NULL,
    id_ramo VARCHAR(100) NOT NULL,
    id_prerrequisito VARCHAR(100) NOT NULL,
    PRIMARY KEY(id_plan,id_ramo,id_prerrequisito),
    CONSTRAINT ck_prerrequisito_distinto CHECK (id_ramo<>id_prerrequisito),
    CONSTRAINT fk_prerrequisito_ramo
       FOREIGN KEY(id_plan,id_ramo)
       REFERENCES public.plan_asignatura(id_plan,id_ramo) ON DELETE CASCADE,
    CONSTRAINT fk_prerrequisito_anterior
       FOREIGN KEY(id_plan,id_prerrequisito)
       REFERENCES public.plan_asignatura(id_plan,id_ramo) ON DELETE CASCADE
);
-- Cada prerrequisito DEBE pertenecer al mismo plan y ubicarse antes de la materia.
-- Al exigir semestre estrictamente menor, tampoco pueden formarse ciclos.
CREATE OR REPLACE FUNCTION public.validar_semestre_prerrequisito()
RETURNS TRIGGER LANGUAGE plpgsql AS $$
DECLARE semestre_materia INTEGER; semestre_prev INTEGER;
BEGIN
   SELECT semestre INTO semestre_materia FROM public.plan_asignatura
     WHERE id_plan=NEW.id_plan AND id_ramo=NEW.id_ramo;
   SELECT semestre INTO semestre_prev FROM public.plan_asignatura
     WHERE id_plan=NEW.id_plan AND id_ramo=NEW.id_prerrequisito;
   IF semestre_materia IS NULL OR semestre_prev IS NULL THEN
      RAISE EXCEPTION 'Ambos ramos deben estar asociados al mismo plan'
        USING ERRCODE='23514';
   END IF;
   IF semestre_prev>=semestre_materia THEN
      RAISE EXCEPTION 'El prerrequisito debe ser de un semestre anterior'
        USING ERRCODE='23514';
   END IF;
   RETURN NEW;
END;
$$;
DROP TRIGGER IF EXISTS tr_validar_semestre_prerrequisito ON public.asignatura_prerrequisito;
CREATE TRIGGER tr_validar_semestre_prerrequisito
BEFORE INSERT OR UPDATE ON public.asignatura_prerrequisito
FOR EACH ROW EXECUTE FUNCTION public.validar_semestre_prerrequisito();
-- Impide mover materias a semestres que invaliden los prerequisitos ya asociados.
CREATE OR REPLACE FUNCTION public.validar_movimiento_semestre_plan()
RETURNS TRIGGER LANGUAGE plpgsql AS $$
BEGIN
 IF NEW.semestre<>OLD.semestre AND EXISTS (
   SELECT 1 FROM public.asignatura_prerrequisito pr
   JOIN public.plan_asignatura p ON p.id_plan=pr.id_plan
       AND p.id_ramo=CASE WHEN pr.id_ramo=NEW.id_ramo THEN pr.id_prerrequisito ELSE pr.id_ramo END
   WHERE pr.id_plan=NEW.id_plan AND (pr.id_ramo=NEW.id_ramo OR pr.id_prerrequisito=NEW.id_ramo)
   AND (CASE WHEN pr.id_ramo=NEW.id_ramo THEN p.semestre>=NEW.semestre ELSE NEW.semestre>=p.semestre END)
 ) THEN
   RAISE EXCEPTION 'Nuevo semestre incompatible con prerrequisitos existentes'
       USING ERRCODE='23514';
 END IF;
 RETURN NEW;
END;
$$;
DROP TRIGGER IF EXISTS tr_validar_movimiento_semestre_plan ON public.plan_asignatura;
CREATE TRIGGER tr_validar_movimiento_semestre_plan
BEFORE UPDATE OF semestre ON public.plan_asignatura
FOR EACH ROW EXECUTE FUNCTION public.validar_movimiento_semestre_plan();
COMMIT;
