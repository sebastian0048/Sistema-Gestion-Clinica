#pragma once

#include <string>

using namespace std;

// Patron Strategy: encapsula el calculo de tarifa segun el tipo de seguro.
class TarifaStrategy {
public:
    virtual ~TarifaStrategy() = default;
    virtual double calcular(double montoBase) const = 0;
    virtual string nombre() const = 0;
    virtual string descripcionModificadores() const { return "Ninguno"; }
};

class ParticularStrategy final : public TarifaStrategy {
public:
    double calcular(double montoBase) const override {
        return montoBase;
    }
    string nombre() const override {
        return "Particular";
    }
};

class SeguroPrivadoStrategy final : public TarifaStrategy {
public:
    double calcular(double montoBase) const override {
        return montoBase * 0.80;
    }
    string nombre() const override {
        return "Seguro privado";
    }
};

class SisStrategy final : public TarifaStrategy {
public:
    double calcular(double montoBase) const override {
        return montoBase * 0.50;
    }
    string nombre() const override {
        return "SIS";
    }
};
