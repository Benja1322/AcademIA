#include "config/Entorno.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "util/Registro.h"
#include "util/Texto.h"

namespace fs = std::filesystem;

std::map<std::string, std::string>& Entorno::valores() {
    static std::map<std::string, std::string> mapa;
    return mapa;
}

void Entorno::cargar() {
    fs::path directorio = fs::current_path();
    for (int nivel = 0; nivel < 4; ++nivel) {
        fs::path candidato = directorio / ".env";
        if (fs::exists(candidato)) {
            leerArchivo(candidato.string());
            Registro::info("Configuración leída de " + candidato.string());
            return;
        }
        if (!directorio.has_parent_path() || directorio.parent_path() == directorio) break;
        directorio = directorio.parent_path();
    }
    Registro::info("No se encontró .env; se usan las variables de entorno del sistema.");
}

void Entorno::leerArchivo(const std::string& ruta) {
    std::ifstream archivo(ruta);
    std::string linea;
    while (std::getline(archivo, linea)) {
        linea = Texto::recortar(linea);
        if (linea.empty() || linea[0] == '#') continue;
        if (Texto::empiezaCon(linea, "export ")) linea = Texto::recortar(linea.substr(7));
        auto igual = linea.find('=');
        if (igual == std::string::npos) continue;
        std::string clave = Texto::recortar(linea.substr(0, igual));
        std::string valor = Texto::recortar(linea.substr(igual + 1));
        if (valor.size() >= 2 && (valor.front() == '"' || valor.front() == '\'') && valor.back() == valor.front()) {
            valor = valor.substr(1, valor.size() - 2);
        } else {
            auto comentario = valor.find(" #");
            if (comentario != std::string::npos) valor = Texto::recortar(valor.substr(0, comentario));
        }
        valores()[clave] = valor;
    }
}

std::string Entorno::obtener(const std::string& clave, const std::string& porDefecto) {
    auto it = valores().find(clave);
    if (it != valores().end()) return it->second;
    if (const char* sistema = std::getenv(clave.c_str())) return sistema;
    return porDefecto;
}

int Entorno::obtenerEntero(const std::string& clave, int porDefecto) {
    std::string valor = obtener(clave);
    if (valor.empty()) return porDefecto;
    try {
        return std::stoi(valor);
    } catch (const std::exception&) {
        return porDefecto;
    }
}
