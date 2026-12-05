#pragma once

#include "strategy/TarifaDecorator.hpp"
#include "strategy/TarifaStrategy.hpp"

#include <memory>
#include <stdexcept>
#include <string>

using namespace std;

enum class TipoSeguro {
    Particular,
    SeguroPrivado,
    Sis
};

struct OpcionesTarifa {
    TipoSeguro seguro = TipoSeguro::Particular;
    bool recargoEmergencia = false;
    bool descuentoAdultoMayor = false;
    bool copagoLaboratorio = false;
};

// Patron Factory Method: centraliza la creacion de estrategias y su cadena de decoradores.
class TarifaStrategyFactory {
public:
    static unique_ptr<TarifaStrategy> crearBase(TipoSeguro seguro) {
        switch (seguro) {
            case TipoSeguro::Particular:
                return make_unique<ParticularStrategy>();
            case TipoSeguro::SeguroPrivado:
                return make_unique<SeguroPrivadoStrategy>();
            case TipoSeguro::Sis:
                return make_unique<SisStrategy>();
        }
        throw invalid_argument("Tipo de seguro no valido.");
    }

    static unique_ptr<TarifaStrategy> crear(const OpcionesTarifa& opciones) {
        auto estrategia = crearBase(opciones.seguro);
        if (opciones.descuentoAdultoMayor) {
            estrategia = make_unique<DescuentoAdultoMayorDecorator>(move(estrategia));
        }
        if (opciones.recargoEmergencia) {
            estrategia = make_unique<RecargoEmergenciaDecorator>(move(estrategia));
        }
        if (opciones.copagoLaboratorio) {
            estrategia = make_unique<CopagoLaboratorioDecorator>(move(estrategia));
        }
        return estrategia;
    }

    static TipoSeguro desdeTexto(const string& texto) {
        if (texto.find("Particular") != string::npos || texto == "1") {
            return TipoSeguro::Particular;
        }
        if (texto.find("privado") != string::npos || texto.find("Privado") != string::npos || texto == "2") {
            return TipoSeguro::SeguroPrivado;
        }
        if (texto.find("SIS") != string::npos || texto.find("sis") != string::npos || texto == "3") {
            return TipoSeguro::Sis;
        }
        throw invalid_argument("Aseguradora no reconocida: " + texto);
    }
};
