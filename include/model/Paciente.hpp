#pragma once

#include "model/Persona.hpp"

#include <string>
#include <utility>

using namespace std;

class Paciente final : public Persona {
public:
    string dni;
    string fechaNacimiento;  // Formato AAAA-MM-DD
    string telefono;
    string correo;

    Paciente() = default;
    Paciente(int idValor,
             string dniValor,
             string nombreValor,
             string fechaNacValor,
             string telefonoValor = "",
             string correoValor = "")
        : Persona(idValor, move(nombreValor)),
          dni(move(dniValor)),
          fechaNacimiento(move(fechaNacValor)),
          telefono(move(telefonoValor)),
          correo(move(correoValor)) {}

    string tipoPersona() const override { return "Paciente"; }
    string identificador() const override { return "DNI " + dni; }
};
