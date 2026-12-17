#include "seguridad/Hasher.h"

#include <stdexcept>
#include <vector>

#include <argon2.h>

#include "seguridad/Cripto.h"
#include "util/Texto.h"

std::string Hasher::hash(const std::string& contrasena) {
    std::string sal = Cripto::bytesAleatorios(LARGO_SAL);
    std::size_t largo = argon2_encodedlen(TIEMPO, MEMORIA_KIB, PARALELISMO, LARGO_SAL, LARGO_HASH, Argon2_id);
    std::vector<char> codificado(largo);
    int resultado = argon2id_hash_encoded(TIEMPO, MEMORIA_KIB, PARALELISMO, contrasena.data(), contrasena.size(),
                                          sal.data(), sal.size(), LARGO_HASH, codificado.data(), codificado.size());
    if (resultado != ARGON2_OK) throw std::runtime_error(std::string("Argon2: ") + argon2_error_message(resultado));
    return std::string(codificado.data());
}

bool Hasher::verificar(const std::string& contrasena, const std::string& hash) {
    argon2_type tipo;
    if (Texto::empiezaCon(hash, "$argon2id$")) tipo = Argon2_id;
    else if (Texto::empiezaCon(hash, "$argon2i$")) tipo = Argon2_i;
    else if (Texto::empiezaCon(hash, "$argon2d$")) tipo = Argon2_d;
    else return false;  // bcrypt no está soportado
    return argon2_verify(hash.c_str(), contrasena.data(), contrasena.size(), tipo) == ARGON2_OK;
}
