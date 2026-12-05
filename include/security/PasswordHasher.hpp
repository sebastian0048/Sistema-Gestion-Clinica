#pragma once

#include <array>
#include <cstdint>
#include <iomanip>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace std;

// Derivacion segura de contrasenas delegada a OpenSSL (PBKDF2-HMAC-SHA256).
class PasswordHasher {
public:
    static constexpr uint32_t ITERACIONES_DEFECTO = 20000u;

    static string generarSal(size_t longitudBytes = 16) {
        array<unsigned char, 32> buf{};
        const size_t n = longitudBytes > buf.size() ? buf.size() : longitudBytes;
        if (RAND_bytes(buf.data(), static_cast<int>(n)) != 1) {
            throw runtime_error("No se pudo generar sal aleatoria con OpenSSL.");
        }
        return bytesAHex(buf.data(), n);
    }

    static string hashConSal(const string& password,
                                  const string& salt,
                                  uint32_t iteraciones = ITERACIONES_DEFECTO) {
        array<unsigned char, 32> dk{};
        const int ok = PKCS5_PBKDF2_HMAC(
            password.c_str(), static_cast<int>(password.size()),
            reinterpret_cast<const unsigned char*>(salt.data()), static_cast<int>(salt.size()),
            static_cast<int>(iteraciones), EVP_sha256(),
            static_cast<int>(dk.size()), dk.data());
        if (ok != 1) {
            throw runtime_error("Error al derivar contraseña con OpenSSL PBKDF2.");
        }
        return "pbkdf2$" + to_string(iteraciones) + "$" + bytesAHex(dk.data(), dk.size());
    }

    static bool verificar(const string& password,
                          const string& salt,
                          const string& hashEsperado) {
        const string prefijo = "pbkdf2$";
        if (hashEsperado.rfind(prefijo, 0) != 0) {
            return false;
        }
        const auto pos = hashEsperado.find('$', prefijo.size());
        if (pos == string::npos) {
            return false;
        }
        uint32_t iteraciones = 0;
        try {
            iteraciones = static_cast<uint32_t>(
                stoul(hashEsperado.substr(prefijo.size(), pos - prefijo.size())));
        } catch (...) {
            return false;
        }
        if (iteraciones < 1000u || iteraciones > 1000000u) {
            return false;
        }
        const string calculado = hashConSal(password, salt, iteraciones);
        return calculado.size() == hashEsperado.size() &&
               CRYPTO_memcmp(calculado.data(), hashEsperado.data(), calculado.size()) == 0;
    }

    static bool esHashLegado(const string& hashAlmacenado) {
        return hashAlmacenado.rfind("pbkdf2$", 0) != 0;
    }

private:
    static string bytesAHex(const unsigned char* data, size_t len) {
        ostringstream oss;
        oss << hex << setfill('0');
        for (size_t i = 0; i < len; ++i) {
            oss << setw(2) << static_cast<unsigned int>(data[i]);
        }
        return oss.str();
    }
};
