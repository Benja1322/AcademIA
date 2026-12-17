# Guía de Integración — AcademIA

Este paquete contiene los archivos nuevos y modificados para reemplazar dentro de la carpeta raíz original de **AcademIATEST**.

## Archivos incluidos
- `CMakeLists.txt`: Configuración unificada (C++17, Boost.Beast, PostgreSQL, `nlohmann/json`).
- `backend/main.cpp`: Registro de controladores POO y arranque del servidor.
- `backend/core/IControlador.h`: Interfaz base de controladores HTTP + helpers JSON/CORS.
- `backend/core/Servidor.h` y `backend/core/Servidor.cpp`: Dispatcher POO sobre Boost.Beast.
- `backend/modelos/Estudiante.h`: Clase `Estudiante` unificada.
- `backend/controladores/ControladorAuth.h`: Adaptador para rutas de autenticación y estudiantes.
- `backend/controladores/ControladorOperativo.h`: Rutas `/api/periodos`, `/api/cursos`, `/api/inscripciones`, `/api/asistencia`.
- `backend/controladores/ControladorSeguimiento.h`: Rutas `/api/calificaciones`, `/api/historial`, `/api/indicadores`.
- `frontend/js/api.js` y `frontend/js/sidebar.js`: Cliente HTTP unificado y menú lateral.
- `frontend/pages/*.html`: Vistas HTML base para los 7 módulos integrados.

## Importante al descomprimir
1. **No se sobrescribe `ConexionBD.h/.cpp` ni `frontend/css/`**: tus credenciales, conexión a PostgreSQL y estilos originales de **AcademIATEST** permanecen intactos.
2. Copia los archivos `.h/.cpp` de dominio de **AcademIAJohanan** dentro de `backend/modulos/` (en sus subcarpetas correspondientes) y enlaza sus métodos dentro de `ControladorOperativo.h` y `ControladorSeguimiento.h`.
3. Verifica la cadena de conexión en `backend/main.cpp` (puerto `5433` o `5432`) antes de compilar con CMake.
