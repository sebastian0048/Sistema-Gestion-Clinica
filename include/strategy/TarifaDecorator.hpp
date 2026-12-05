#pragma once

#include "strategy/TarifaStrategy.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

using namespace std;

// Patron Decorator: agrega recargos o descuentos acumulables sobre cualquier TarifaStrategy.
class TarifaDecorator : public TarifaStrategy {
public:
    explicit TarifaDecorator(unique_ptr<TarifaStrategy> envuelto)
        : envuelto_(move(envuelto)) {}

    string nombre() const override {
        return envuelto_->nombre();
    }

protected:
    string combinarModificador(const string& nuevo) const {
        const string previo = envuelto_->descripcionModificadores();
        if (previo.empty() || previo == "Ninguno") {
            return nuevo;
        }
        return previo + " + " + nuevo;
    }

    unique_ptr<TarifaStrategy> envuelto_;
};

class RecargoEmergenciaDecorator final : public TarifaDecorator {
public:
    using TarifaDecorator::TarifaDecorator;

    double calcular(double montoBase) const override {
        return envuelto_->calcular(montoBase) * 1.15;
    }

    string descripcionModificadores() const override {
        return combinarModificador("Emergencia +15%");
    }
};

class DescuentoAdultoMayorDecorator final : public TarifaDecorator {
public:
    using TarifaDecorator::TarifaDecorator;

    double calcular(double montoBase) const override {
        return max(0.0, envuelto_->calcular(montoBase) * 0.90);
    }

    string descripcionModificadores() const override {
        return combinarModificador("Adulto mayor -10%");
    }
};

class CopagoLaboratorioDecorator final : public TarifaDecorator {
public:
    using TarifaDecorator::TarifaDecorator;

    double calcular(double montoBase) const override {
        return envuelto_->calcular(montoBase) + 25.0;
    }

    string descripcionModificadores() const override {
        return combinarModificador("Laboratorio +S/ 25");
    }
};
