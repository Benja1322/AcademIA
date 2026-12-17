#pragma once

#include <map>
#include <string>

// Los valores del .env tienen prioridad sobre las variables de entorno del sistema.
class Entorno {
public:
    // Busca .env en el directorio actual y hasta tres niveles hacia arriba.
    static void cargar();

    static std::string obtener(const std::string& clave, const std::string& porDefecto = "");
    static int obtenerEntero(const std::string& clave, int porDefecto);

private:
    static std::map<std::string, std::string>& valores();
    static void leerArchivo(const std::string& ruta);
};
