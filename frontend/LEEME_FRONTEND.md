# Frontend HTML + CSS + JavaScript

Copia esta carpeta `frontend` a la raíz del repositorio C++, junto a `backend`.

Incluye página principal y formularios de registro, búsqueda, modificación e historial de cambios de estado, correspondientes a AC-43, AC-44, AC-46 y AC-49.

**No se conecta directamente a PostgreSQL.** Usa `fetch('/api/estudiantes...')` en `js/estudiantes.js`. Debe ejecutarse con el servidor C++ de la entrega completa y abrir `http://127.0.0.1:8080/`.

No funcionarán los datos reales si haces doble clic en `index.html` sin el servidor local. Los botones realizan operaciones sobre la base cuando la API está en ejecución y conectada correctamente.
