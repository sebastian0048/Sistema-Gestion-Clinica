#pragma once

#include <string>

using namespace std;

struct AuditoriaEntry {
    int id = 0;
    string fechaHora;
    string usuario;
    string accion;
    string detalle;
};
