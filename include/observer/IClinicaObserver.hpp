#pragma once

#include <string>

using namespace std;

struct EventoClinica {
    string accion;
    string detalle;
    string usuario;
};

// Patron Observer: notifica a vistas y componentes de auditoria ante cambios en el modelo.
class IClinicaObserver {
public:
    virtual ~IClinicaObserver() = default;
    virtual void alCambiarClinica(const EventoClinica& evento) = 0;
};
