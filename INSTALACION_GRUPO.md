# Instalación de AcademIA (para el grupo)

Guía para dejar AcademIA funcionando en un computador nuevo con Windows.
Toma unos 30–45 minutos la primera vez (la mayor parte son descargas).

Necesitas tres cosas: este proyecto, el respaldo de la base de datos
(`sql/respaldo_academia_pruebas.backup`, ya viene incluido) y las
contraseñas de las cuentas de prueba (pídelas a quien te pasó el proyecto;
no están escritas en ningún archivo).

---

## 1. Instalar los programas

**PostgreSQL 18 y pgAdmin 4**
Descárgalo desde https://www.postgresql.org/download/windows/ e instálalo.
Anota el puerto (por defecto `5432`) y la contraseña del usuario `postgres`.

**MSYS2 (compilador de C++ y bibliotecas)**
1. Instala MSYS2 desde https://www.msys2.org/ en la ruta por defecto `C:\msys64`.
2. Abre la terminal **MSYS2 UCRT64** y ejecuta:

```bash
pacman -Syu
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-boost \
  mingw-w64-ucrt-x86_64-postgresql mingw-w64-ucrt-x86_64-libpqxx \
  mingw-w64-ucrt-x86_64-nlohmann-json mingw-w64-ucrt-x86_64-curl \
  mingw-w64-ucrt-x86_64-openssl mingw-w64-ucrt-x86_64-argon2 \
  mingw-w64-ucrt-x86_64-pkgconf
```

(Si `pacman -Syu` cierra la ventana, ábrela de nuevo y repite el comando.)

**Python 3.11**
Instálalo desde https://www.python.org/downloads/ (versión 3.11.x).
Debe ser 3.11: el modelo predictivo se entrenó con esa versión.

---

## 2. Restaurar la base de datos

> El backend solo arranca si la base se llama exactamente **`academia_pruebas`**.

1. Abre **pgAdmin 4** y conéctate a tu servidor.
2. Clic derecho en **Databases → Create → Database…**, nombre `academia_pruebas`, **Save**.
3. Clic derecho en `academia_pruebas` → **Restore…**
4. En **Filename**, elige `sql/respaldo_academia_pruebas.backup` (formato *Custom or tar*).
5. En la pestaña **Data Options** activa **Do not save → Owner** y **Privileges**.
6. Pulsa **Restore** y espera el mensaje de éxito.

Comprobación (Query Tool sobre `academia_pruebas`):

```sql
SELECT count(*) FROM academia.usuario;   -- debe devolver 4
```

**Migración de roles y permisos.** En el mismo Query Tool abre
`sql/academico_rbac.sql` (Open File) y ejecútalo con **F5**. Habilita la
pantalla *Roles y permisos* del Administrador. Puede ejecutarse más de una vez
y no cambia las asignaciones existentes. Debes repetirla si vuelves a restaurar
el respaldo. Después, el Administrador debe iniciar sesión nuevamente.

**Migración de la simulación curricular.** Ejecuta del mismo modo
`sql/academico_simulacion.sql`. Agrega el permiso `simulacion:ver` a Estudiante,
Jefe de Carrera y Administrador. También puede repetirse, y hace falta tras
restaurar el respaldo. Cada usuario ve la opción al volver a iniciar sesión.

Para deshacer ambas migraciones existe `sql/revertir_rbac_simulacion.sql`.
Para revisar su estado sin modificar nada, ejecuta
`sql/verificacion_migraciones.sql`. El orden de ejecución, la reversión y
las pruebas están detallados en `docs/MIGRACIONES_Y_PRUEBAS.md`.

---

## 3. Configurar el archivo `.env`

En la carpeta del proyecto, copia `.env.example` y renombra la copia a `.env`.
Edita estos valores:

```
DB_PORT=5432                 # el puerto de TU PostgreSQL
DB_PASSWORD=tu_contraseña    # la contraseña de TU usuario postgres
JWT_SECRET_KEY=              # inventa un texto largo y aleatorio (40+ caracteres)
```

El `.env` es personal: **no lo compartas ni lo subas a GitHub**.

**IA generativa (opcional).** Sin configurarla, las recomendaciones salen del
motor de reglas, igual que siempre. Para activarla agrega a tu `.env`:

```
LLM_HABILITADO=true
LLM_PROVEEDOR=anthropic      # openai (o compatible), anthropic o gemini
LLM_API_KEY=tu_clave
LLM_MODELO=                  # obligatorio con openai y gemini
```

Las demás opciones están explicadas en `.env.example`. Al proveedor solo se
envían datos anónimos (asignatura, promedio, entregas y resultado predictivo),
nunca RUT ni nombres. Si el proveedor falla, se muestran las reglas. Cada
recomendación nueva puede tener costo en tu cuenta del proveedor. Reinicia
AcademIA después de cambiar el `.env`.

---

## 4. Crear el entorno de Python de la IA

Abre **PowerShell** en la carpeta del proyecto y ejecuta:

```powershell
py -3.11 -m venv IA\venv_local
IA\venv_local\Scripts\python.exe -m pip install -r IA\requirements.txt
```

---

## 5. Compilar el backend

En la misma PowerShell:

```powershell
$env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
cmake -S . -B build-ucrt-local -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DCMAKE_C_COMPILER=C:/msys64/ucrt64/bin/gcc.exe -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe
cmake --build build-ucrt-local
```

Debe terminar con `Linking CXX executable servidor_estudiantes.exe`.

---

## 6. Iniciar AcademIA

```powershell
.\iniciar_windows.cmd
```

Se abre una ventana extra con el servicio de IA (no la cierres) y la
terminal muestra `Controladores registrados: 8`. Abre
**http://127.0.0.1:8080/** e inicia sesión con una cuenta de prueba.

---

## Problemas frecuentes

| Mensaje | Solución |
|---|---|
| `Base de datos de pruebas o esquema incorrecto` | La base no se llama `academia_pruebas` o la restauración falló. Repite el paso 2. |
| `password authentication failed` | Revisa `DB_PORT` y `DB_PASSWORD` en `.env`. |
| `La versión de scikit-learn no coincide` | Reinstala con `IA\requirements.txt` (debe ser scikit-learn 1.9.1). |
| `No se encontró el entorno de Python de la IA` | Falta el paso 4: debe existir `IA\venv_local`. |
| `cannot open output file servidor_estudiantes.exe` al compilar | AcademIA está corriendo: ciérralo y vuelve a compilar. |
| Falta *Roles y permisos* o *Simulación* en el menú | Ejecuta las migraciones del paso 2 e inicia sesión nuevamente. |
| Las recomendaciones no usan la IA generativa | Mira la terminal: el mensaje `IA generativa no utilizada` indica el motivo. |
| Predicciones "servicio no disponible" | Cierra todas las ventanas de AcademIA y vuelve a ejecutar `iniciar_windows.cmd` (genera una clave interna nueva en cada inicio). |
