-- DATOS FICTICIOS SOLO PARA PRUEBAS. Requiere academico_en_curso.sql.
-- Agrega un plan y cuatro ramos; no cambia estudiantes ni asignaciones existentes.
-- Ejecutar SOLO si deseas una malla de ejemplo para la carrera CAR001 del respaldo original.
BEGIN;
INSERT INTO public.plan_estudios (id_plan,id_carrera,nombre_plan,anio_plan)
VALUES ('PLAN-DEMO-2026','CAR001','Plan de demostración Ingeniería Informática',2026)
ON CONFLICT (id_plan) DO NOTHING;
INSERT INTO public.ramo (id_ramo,nombre_ramo,descripcion,cantidad_creditos,numero_semestre) VALUES
('RAM-DEMO-01','Introducción a la Programación','Asignatura ficticia para pruebas',6,1),
('RAM-DEMO-02','Matemática I','Asignatura ficticia para pruebas',6,1),
('RAM-DEMO-03','Estructuras de Datos','Asignatura ficticia para pruebas',6,2),
('RAM-DEMO-04','Bases de Datos','Asignatura ficticia para pruebas',6,3)
ON CONFLICT (id_ramo) DO NOTHING;
INSERT INTO public.plan_asignatura (id_plan,id_ramo,semestre) VALUES
('PLAN-DEMO-2026','RAM-DEMO-01',1),('PLAN-DEMO-2026','RAM-DEMO-02',1),
('PLAN-DEMO-2026','RAM-DEMO-03',2),('PLAN-DEMO-2026','RAM-DEMO-04',3)
ON CONFLICT (id_plan,id_ramo) DO NOTHING;
COMMIT;
