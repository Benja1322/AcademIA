# Integración del Módulo de Funcionarios en AcademIATEST

Descomprime este archivo dentro de la carpeta raíz `AcademIATEST/` permitiendo sobrescribir los archivos existentes.

## Arquitectura POO unificada
- `backend/core/IControlador.hpp` y `backend/core/ServidorHttp.hpp/.cpp`: Servidor HTTP único sobre Boost.Beast que despacha a controladores POO y sirve `frontend/`.
- `backend/controladores/ControladorEstudiantesAcademico.hpp/.cpp`: Encapsula todas las rutas de Estudiantes, Facultades, Carreras, Planes, Asignaturas, Malla y Ficha de `AcademIATEST`.
- `backend/controladores/ControladorFuncionarios.hpp/.cpp`: Encapsula las rutas de Sesión JWT, Perfil, Funcionarios, Usuarios, Roles/Permisos y Recuperación de Contraseña sobre Boost.Beast (sin depender de `cpp-httplib`).
- `backend/funcionarios/`: Dominio POO completo (`modelos`, `repositorios`, `servicios`, `seguridad`, `dominio`, `db`, `config`, `util`), con `EstudianteCuenta` renombrado para evitar colisión ODR con `backend/modelos/Estudiante.hpp`.

## Limpieza recomendada antes de recompilar
Si conservas archivos temporales de pruebas anteriores que ya no se usan, puedes eliminarlos:
- `backend/modelos/Estudiante.h` (mantener `Estudiante.hpp` y `Estudiante.cpp`)
- `backend/core/Servidor.h` y `backend/core/Servidor.cpp` (reemplazados por `ServidorHttp.hpp/.cpp`)
- `backend/controladores/ControladorAuth.h`, `ControladorOperativo.h`, `ControladorSeguimiento.h`

## Configuración y compilación (MSYS2 UCRT64)
1. Agrega `JWT_SECRET_KEY` a tu archivo `.env` (ver `.env.example`).
2. Recompila el ejecutable `servidor_estudiantes.exe`:
   ```bash
   cmake -S . -B build-ucrt -G Ninja
   cmake --build build-ucrt
   ```
3. Inicia con `iniciar_windows.cmd` y abre `http://127.0.0.1:8080`.
