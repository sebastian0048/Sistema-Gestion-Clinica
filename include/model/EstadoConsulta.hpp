#pragma once

#include <memory>
#include <stdexcept>
#include <string>

using namespace std;

enum class EstadoConsulta {
    Programada,
    Atendida,
    Cancelada
};

inline string estadoConsultaATexto(EstadoConsulta estado) {
    switch (estado) {
        case EstadoConsulta::Programada:
            return "Programada";
        case EstadoConsulta::Atendida:
            return "Atendida";
        case EstadoConsulta::Cancelada:
            return "Cancelada";
    }
    return "Programada";
}

inline EstadoConsulta textoAEstadoConsulta(const string& texto) {
    if (texto == "Programada") {
        return EstadoConsulta::Programada;
    }
    if (texto == "Atendida") {
        return EstadoConsulta::Atendida;
    }
    if (texto == "Cancelada") {
        return EstadoConsulta::Cancelada;
    }
    throw invalid_argument("Estado de consulta no reconocido: " + texto);
}

// Patron State: encapsula las reglas de transicion validas entre estados de una consulta.
class IEstadoConsultaState {
public:
    virtual ~IEstadoConsultaState() = default;
    virtual EstadoConsulta tipo() const noexcept = 0;
    virtual bool puedeTransicionarA(EstadoConsulta destino) const noexcept = 0;
    virtual bool esEditable() const noexcept = 0;
};

class EstadoProgramadaState final : public IEstadoConsultaState {
public:
    EstadoConsulta tipo() const noexcept override { return EstadoConsulta::Programada; }
    bool puedeTransicionarA(EstadoConsulta destino) const noexcept override {
        return destino == EstadoConsulta::Atendida || destino == EstadoConsulta::Cancelada;
    }
    bool esEditable() const noexcept override { return true; }
};

class EstadoAtendidaState final : public IEstadoConsultaState {
public:
    EstadoConsulta tipo() const noexcept override { return EstadoConsulta::Atendida; }
    bool puedeTransicionarA(EstadoConsulta destino) const noexcept override {
        return destino == EstadoConsulta::Cancelada;
    }
    bool esEditable() const noexcept override { return false; }
};

class EstadoCanceladaState final : public IEstadoConsultaState {
public:
    EstadoConsulta tipo() const noexcept override { return EstadoConsulta::Cancelada; }
    bool puedeTransicionarA(EstadoConsulta destino) const noexcept override {
        return destino == EstadoConsulta::Programada;
    }
    bool esEditable() const noexcept override { return false; }
};

inline unique_ptr<IEstadoConsultaState> crearEstadoConsulta(EstadoConsulta estado) {
    switch (estado) {
        case EstadoConsulta::Programada:
            return make_unique<EstadoProgramadaState>();
        case EstadoConsulta::Atendida:
            return make_unique<EstadoAtendidaState>();
        case EstadoConsulta::Cancelada:
            return make_unique<EstadoCanceladaState>();
    }
    return make_unique<EstadoProgramadaState>();
}
