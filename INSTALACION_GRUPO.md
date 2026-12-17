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
terminal muestra `Controladores registrados: 5`. Abre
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
| Predicciones "servicio no disponible" | Cierra todas las ventanas de AcademIA y vuelve a ejecutar `iniciar_windows.cmd` (genera una clave interna nueva en cada inicio). |
