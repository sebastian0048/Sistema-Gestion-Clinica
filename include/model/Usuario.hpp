#pragma once

#include <stdexcept>
#include <string>

using namespace std;

enum class RolUsuario {
    Recepcionista,
    Administrador
};

inline string rolATexto(RolUsuario rol) {
    switch (rol) {
        case RolUsuario::Administrador:
            return "Administrador";
        case RolUsuario::Recepcionista:
            return "Recepcionista";
    }
    return "Recepcionista";
}

inline RolUsuario textoARol(const string& texto) {
    if (texto == "Administrador") {
        return RolUsuario::Administrador;
    }
    if (texto == "Recepcionista") {
        return RolUsuario::Recepcionista;
    }
    throw invalid_argument("Rol de usuario no reconocido: " + texto);
}

struct Usuario {
    int id = 0;
    string username;
    string nombreCompleto;
    string passwordHash;
    string salt;
    RolUsuario rol = RolUsuario::Recepcionista;
    bool activo = true;
};
