#pragma once

#include "model/EstadoConsulta.hpp"

#include <string>

using namespace std;

struct Consulta {
    int id = 0;
    string fechaHora;
    int pacienteId = 0;
    string pacienteDni;
    string pacienteNombre;
    int medicoId = 0;
    string medicoNombre;
    string especialidad;
    string aseguradora;
    string modificadores;
    double montoBase = 0.0;
    double montoFinal = 0.0;
    EstadoConsulta estado = EstadoConsulta::Programada;
    string observaciones;
};
