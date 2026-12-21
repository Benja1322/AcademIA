# Alcance del Jefe de Carrera: excepciones

El Jefe de Carrera solo ve y modifica los datos de **sus** carreras
(las de `academia.carrera_funcionario` con cargo `Jefe de Carrera`).
El backend aplica esa regla en todas las rutas. La única fuente es la
clase `AlcanceCarrera`
(`backend/seguridad_academica/AlcanceCarrera.{hpp,cpp}`).

Hay **tres excepciones** a la regla. Están agrupadas en
`PoliticaAlcanceCarrera`
(`backend/seguridad_academica/PoliticaAlcanceCarrera.{hpp,cpp}`) y cada
una se puede desactivar en `.env`. Todas vienen **activas**, que es como
funcionaba AcademIA hasta ahora: si no se configura nada, el
comportamiento no cambia.

Al iniciar, el servidor muestra la configuración vigente:

```
Excepciones del Jefe de Carrera: cursos que dicta = si, cursos con alumnos propios (lectura) = si, estudiantes sin malla = si.
```

El Administrador nunca está limitado. Docente y Estudiante tienen sus
propias reglas, que estas excepciones no cambian.

---

## 1. Cursos que dicta personalmente

| | |
|---|---|
| Variable | `ALCANCE_JEFE_CURSOS_DICTADOS` (por defecto `true`) |
| Qué permite | Si la cuenta tiene **además** el rol Docente, conserva los cursos donde figura como `curso.rut_funcionario`, aunque la asignatura no esté en una malla de su carrera. Puede leerlos y modificarlos. |
| Dónde se decide | Constructor de `AlcanceCarrera` (guarda el RUT en `docente_`). `parametroDocente()` lo entrega a las consultas. |
| Dónde se aplica | `sqlCurso()` (condición `c.rut_funcionario = docente`), `exigirCurso`, `exigirEvaluacion`, `exigirInscripcion`, `cursosVisibles`, `inscripcionesVisibles`; `ControladorReportes.cpp` (`parametroDocente()` en `GET /api/reportes/resumen`). |
| Rutas afectadas | `GET/PUT /api/cursos/:id`, `PATCH /api/cursos/:id/cerrar`, `GET /api/cursos`, evaluaciones, calificaciones e inscripciones del curso, predicciones y recomendaciones por inscripción, `GET /api/reportes/resumen` y `GET /api/reportes/cursos/:id`. |
| Si se desactiva | Un jefe que también es docente pierde acceso a los cursos de otra carrera que dicta. Un jefe **sin** carrera a cargo que solo era docente recibe 403 en todas estas rutas. |

## 2. Lectura de cursos de otra carrera con alumnos propios

| | |
|---|---|
| Variable | `ALCANCE_JEFE_CURSOS_CON_ALUMNOS` (por defecto `true`) |
| Qué permite | Consultar, **sin modificar**, un curso de otra carrera si en él hay inscrito al menos un estudiante de su carrera. Dentro de ese curso solo ve a sus propios estudiantes. |
| Dónde se aplica | `AlcanceCarrera::sqlLecturaCurso()`, usado por `exigirLecturaCurso` y `cursosVisibles`, y por `RepositorioReportes.cpp` (reporte por curso). |
| Rutas afectadas | `GET /api/cursos`, `GET /api/cursos/:id`, `GET /api/reportes/cursos/:id`. |
| Si se desactiva | Esos cursos dejan de aparecer en la lista y su detalle responde 403. Las inscripciones de sus propios estudiantes siguen visibles en `GET /api/inscripciones`, porque se filtran por estudiante y no por curso. |

## 3. Estudiantes sin malla

| | |
|---|---|
| Variable | `ALCANCE_JEFE_ESTUDIANTES_SIN_MALLA` (por defecto `true`) |
| Qué permite | Ver a los estudiantes que todavía no tienen ninguna trayectoria (`estudiante_malla`), para poder asignarles una malla de su carrera. |
| Dónde se aplica | `AlcanceCarrera::sqlExcepcionSinMalla()`, usado por `exigirEstudianteOSinMalla` (ficha, historial de estados y asignación de trayectoria en `ControladorEstudiantesAcademico.cpp`) y por `RepositorioEstudiantes.cpp` (lista de estudiantes). |
| Rutas afectadas | `GET /api/estudiantes`, `GET /api/estudiantes/:rut` y las operaciones de trayectoria de un estudiante sin malla. |
| También afecta | El panel de jefatura informa cuántos estudiantes de la institución esperan malla (`totales.estudiantes_sin_malla_institucion`) solo si esta excepción está activa. Si está desactivada, ese dato tampoco se entrega. |
| Si se desactiva | Solo el Administrador puede ver y asignar malla a estudiantes nuevos. |

---

## Hallazgo: la base de datos ya limita dos de las excepciones

El disparador `academia.fn_validar_inscripcion_academica` solo permite
inscribir a un estudiante con trayectoria **activa** y en asignaturas de
**su** malla. Por eso:

- **Excepción 2.** Un curso "de otra carrera" con alumnos propios solo
  aparece en asignaturas compartidas por varias mallas (que ya están en
  el alcance) o en inscripciones anteriores a esa regla. En la práctica
  casi nunca se usa.
- **Indicador "sin malla" del jefe.** Un estudiante sin malla no puede
  tener inscripciones nuevas, así que el conteo por carrera (los que
  tienen inscripciones en asignaturas de la carrera) normalmente es 0.
  Por eso el panel muestra además los que esperan malla en la
  institución.

## Para revisar con el equipo

1. **Excepción 1.** ¿Un jefe que también es docente debe poder
   **modificar** (no solo leer) cursos de otra carrera que dicta? Hoy
   puede.
2. **Excepción 2.** ¿Se mantiene, dado que el disparador de inscripción
   la vuelve casi inútil? Desactivarla simplifica la regla.
3. **Excepción 3.** ¿Cualquier jefe debe ver a **todos** los
   estudiantes sin malla de la institución (con RUT y nombre)? La otra
   opción es que solo el Administrador asigne la primera malla.
4. **Varias carreras.** Hoy un jefe con dos carreras ve ambas sumadas
   y puede filtrar con `id_carrera`. ¿Es lo esperado?
5. **Datos antiguos.** ¿Existen en la base real inscripciones de
   estudiantes que hoy no tienen malla? Se pueden contar con la
   consulta 8 de `sql/verificacion_migraciones.sql`.

## Cómo probar un cambio de configuración

1. Cambiar la variable en `.env` y reiniciar el servidor. Comprobar la
   línea "Excepciones del Jefe de Carrera" en la consola.
2. Iniciar sesión como jefe y revisar `GET /api/cursos`,
   `GET /api/estudiantes` y el panel de jefatura.
3. Ejecutar `python herramientas/verificar_funciones.py` y
   `python herramientas/regresion_api.py` (ver
   `docs/MIGRACIONES_Y_PRUEBAS.md`).
