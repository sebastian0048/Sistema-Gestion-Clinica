#pragma once

#include "model/Persona.hpp"

#include <string>
#include <utility>

using namespace std;

class Medico final : public Persona {
public:
    string cmp;
    string especialidad;

    Medico() = default;
    Medico(int idValor,
           string cmpValor,
           string nombreValor,
           string especialidadValor)
        : Persona(idValor, move(nombreValor)),
          cmp(move(cmpValor)),
          especialidad(move(especialidadValor)) {}

    string tipoPersona() const override { return "Médico"; }
    string identificador() const override { return cmp; }
    string resumen() const override {
        return nombre + " - " + especialidad + " (" + cmp + ")";
    }
};
