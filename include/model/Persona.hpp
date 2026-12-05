#pragma once

#include <string>
#include <utility>

using namespace std;

// Clase base abstracta de dominio (Herencia y Polimorfismo POO):
// compartida por Paciente y Medico con comportamiento polimorfico real.
class Persona {
public:
    int id = 0;
    string nombre;

    Persona() = default;
    Persona(int idValor, string nombreValor)
        : id(idValor), nombre(move(nombreValor)) {}
    virtual ~Persona() = default;

    virtual string tipoPersona() const = 0;
    virtual string identificador() const = 0;

    virtual string resumen() const {
        return nombre + " - " + identificador();
    }
};
