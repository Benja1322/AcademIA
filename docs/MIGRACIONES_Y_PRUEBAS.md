# Migraciones, reversión y pruebas

Cómo aplicar las dos migraciones opcionales, cómo deshacerlas y cómo
comprobar que indicadores, permisos, historial y simulación funcionan
sin afectar lo anterior.

> Ninguna migración se ejecuta sola: el servidor no modifica el esquema
> al iniciar (muestra `Migraciones automaticas deshabilitadas.`). Antes
> de tocar una base con datos reales, haz un respaldo (pgAdmin → Backup).

---

## 1. Orden de ejecución

Base: `academia_pruebas`, esquema `academia`. En pgAdmin 4: Query Tool →
Open File → **F5**.

| Paso | Archivo | Qué hace |
|---|---|---|
| 0 | `sql/verificacion_migraciones.sql` | Solo lectura. Muestra el estado actual (las dos deberían figurar `PENDIENTE`). |
| 1 | `sql/academico_rbac.sql` | Crea el permiso `roles:gestionar` (solo para el Administrador) y la tabla `academia.auditoria_rol_permiso` con sus índices. |
| 2 | `sql/academico_simulacion.sql` | Crea el permiso `simulacion:ver` y lo asigna a Estudiante, Jefe de Carrera y Administrador. |
| 3 | `sql/verificacion_migraciones.sql` | Las dos deben figurar `APLICADA` y `estado_administrador` debe ser `OK`. |
| 4 | Reiniciar el servidor | La consola debe mostrar `academico_rbac.sql: aplicada` y `academico_simulacion.sql: aplicada`. |
| 5 | Volver a iniciar sesión | Los permisos nuevos llegan al menú con la sesión nueva. |

Las migraciones son independientes: en cualquier orden el resultado es
el mismo (probado). Se recomienda el orden de la tabla.

Si se restaura otra vez `sql/respaldo_academia_pruebas.backup`, hay que
repetir los pasos 1 a 5, porque el respaldo no las incluye.

### Garantías (probadas sobre una copia del respaldo)

- **Idempotentes.** Ejecutar cada una 3 veces deja exactamente la misma
  matriz de permisos que ejecutarla una vez.
- **Solo agregan.** No modifican ni borran asignaciones existentes. Por
  ejemplo, `predicciones:generar` sigue asignado a los cuatro roles.
- **Respetan los cambios posteriores.** Si después se le quita
  `simulacion:ver` a un rol desde la pantalla, volver a ejecutar la
  migración no se lo devuelve.
- **Validan la base.** En una base equivocada se detienen con
  `No existe el esquema academia...` sin cambiar nada.
- **Transaccionales.** Si algo falla en medio, no queda nada a medias.

## 2. Reversión

| Archivo | Qué hace |
|---|---|
| `sql/revertir_rbac_simulacion.sql` | Quita `roles:gestionar` y `simulacion:ver` con todas sus asignaciones. Conserva la tabla de auditoría (el historial). |
| `DROP TABLE academia.auditoria_rol_permiso;` | Opcional y definitivo: borra el historial de cambios. Está comentado al final del archivo de reversión. |

Probado: después de revertir (y del `DROP` opcional), la matriz de
permisos queda idéntica a la del respaldo original. Volver a migrar
después funciona normalmente.

Los cambios de permisos que alguien haya hecho desde la pantalla
**no** se deshacen al revertir. Quedan listados en el historial
(tabla de auditoría) para revertirlos a mano si hace falta.

Sin las migraciones, AcademIA funciona igual que antes. La pantalla
*Roles y permisos*, su historial y la simulación responden 403.

## 3. Variables de entorno nuevas (todas opcionales)

Todas están documentadas en `.env.example`. Sus valores por defecto
mantienen el comportamiento anterior.

| Variable | Defecto | Efecto |
|---|---|---|
| `SIMULACION_OFERTA_PERIODO` | `true` | El primer semestre proyectado usa los cursos ya creados para el próximo período. Con `false` se supone que todo se dicta. |
| `ALCANCE_JEFE_CURSOS_DICTADOS` | `true` | Ver `docs/ALCANCE_JEFE_CARRERA.md`. |
| `ALCANCE_JEFE_CURSOS_CON_ALUMNOS` | `true` | Ídem. |
| `ALCANCE_JEFE_ESTUDIANTES_SIN_MALLA` | `true` | Ídem. |
| `LLM_*` | `LLM_HABILITADO=false` | Sin cambios de contrato. Ahora la consola informa al iniciar si la IA generativa está deshabilitada, mal configurada (y por qué) o habilitada. Nunca muestra la clave. |

## 4. Verificación automática

Con el servidor iniciado y la base migrada:

```powershell
$env:ACADEMIA_REG_ADMINISTRADOR = "usuario:contraseña"
$env:ACADEMIA_REG_JEFE          = "usuario:contraseña"
$env:ACADEMIA_REG_DOCENTE       = "usuario:contraseña"
$env:ACADEMIA_REG_ESTUDIANTE    = "usuario:contraseña"
python herramientas/verificar_funciones.py --url http://127.0.0.1:8080
```

Revisa indicadores, matriz de permisos, historial y simulación por rol.
No modifica la base de datos. Termina con
`N comprobaciones correctas, 0 fallas.` (código de salida 0). En una base
sin migrar marca como falla el historial y la simulación, que es lo
esperado.

## 5. Regresión de lo que ya existía

```powershell
# Antes de actualizar (versión anterior en ejecución):
python herramientas/regresion_api.py capturar C:\temp\antes.json
# Después de actualizar, compilar, reiniciar y migrar:
python herramientas/regresion_api.py capturar C:\temp\despues.json
python herramientas/regresion_api.py comparar C:\temp\antes.json C:\temp\despues.json --permiso-nuevo roles:gestionar --permiso-nuevo simulacion:ver
```

Resultado esperado: 440 respuestas comparadas y **15 diferentes**,
todas de la cuenta JEFE (`/api/carreras`, `/api/cursos`, `/api/mallas`,
`/api/planes`, `/api/funcionarios`, `/api/reportes/resumen`, ...). Son
el alcance por carrera: el jefe ya no ve datos de otras carreras.
Cualquier diferencia de ADMINISTRADOR, DOCENTE, ESTUDIANTE o ANONIMO es
una regresión. Las capturas tienen datos personales: bórralas al
terminar.

## 6. Checklist manual

### Indicadores

- [ ] Administrador → *Panel institucional*: cinco tarjetas, comparación
      por carrera y por período. Ningún `NaN`, `undefined` ni celda vacía.
- [ ] Una carrera o período sin notas muestra "Sin notas" o "Sin
      resultados" en gris (con el motivo al pasar el cursor), no `0`.
- [ ] Con menos de 5 resultados finales, la tasa dice "Muestra pequeña"
      o `(n=…)`.
- [ ] Jefe → *Panel de jefatura*: "Estudiantes activos" dice "N sin
      malla asignada en la carrera; M en la institución esperan malla".
      M coincide con el número del Administrador.
- [ ] El texto bajo las tarjetas explica ambos criterios.
- [ ] Jefe con `?id_carrera=` de otra carrera → mensaje de acceso
      denegado, sin datos.

### Permisos e historial

- [ ] Administrador → *Roles y permisos*: aparece "Historial de
      cambios" bajo la matriz.
- [ ] Quitar un permiso y guardar → la primera fila del historial es
      "− Quitado" con tu usuario. Devolverlo → "+ Agregado".
- [ ] Filtros: rol, cambio, usuario y fechas. "Limpiar" vuelve a la
      lista completa. Un filtro sin resultados dice "Ningún cambio
      coincide con los filtros".
- [ ] "Desde" posterior a "Hasta" → mensaje de error, sin romper la
      página.
- [ ] Más de 25 cambios → aparecen "Anteriores / Siguientes".
- [ ] Jefe, Docente y Estudiante → la página dice "Acceso denegado".
- [ ] En el celular, los filtros se apilan y la tabla se desplaza
      dentro de su marco.

### Simulación

- [ ] Sin período futuro, o con uno sin cursos: aviso destacado "⚠
      Proyección basada en supuestos..." que nombra el motivo.
- [ ] Crear un curso en el próximo período solo para algunas
      asignaturas de la malla: las demás aparecen en "Sin curso en
      AAAA-S (se mueven al semestre siguiente)", el escenario lleva la
      etiqueta "⚠ Oferta AAAA-S" y los "Supuestos" se abren solos.
- [ ] Si nada de lo cursable tiene curso, el semestre 1 dice "Sin
      asignaturas: ..." y el total aumenta.
- [ ] Un escenario que no puede completarse lleva "⚠ Incompleta".
- [ ] Con `SIMULACION_OFERTA_PERIODO=false`, la oferta se ignora y el
      aviso lo explica.
- [ ] Docente → acceso denegado. Estudiante → solo su propia malla.

### Consola del servidor al iniciar

- [ ] `Controladores registrados: 8`.
- [ ] `academico_rbac.sql: aplicada` y `academico_simulacion.sql: aplicada`.
- [ ] Línea de la IA generativa. Con `LLM_HABILITADO=false`, dice
      deshabilitada.
- [ ] Línea de las excepciones del Jefe de Carrera (por defecto, todas
      "si").

## 7. Limitaciones conocidas

- La oferta registrada solo se usa para el **primer** semestre
  proyectado. Para los siguientes no hay datos y se supone que todo se
  dicta.
- El plan se arma con una regla voraz (prioriza lo que destraba más
  asignaturas). No es un óptimo: limitar el primer semestre puede
  cambiar el largo total en más de un semestre, en ambos sentidos.
- Las fechas del historial se filtran según la zona horaria de la
  sesión de PostgreSQL. Las horas que se muestran son las del
  navegador.
