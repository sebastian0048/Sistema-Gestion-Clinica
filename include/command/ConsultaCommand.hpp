#pragma once

#include <memory>
#include <stack>
#include <string>

using namespace std;

// Patron Command: encapsula operaciones sobre consultas para soportar Deshacer (Undo).
class IComandoClinica {
public:
    virtual ~IComandoClinica() = default;
    virtual void ejecutar() = 0;
    virtual void deshacer() = 0;
    virtual string descripcion() const = 0;
};

class HistorialComandos {
public:
    void ejecutarYGuardar(unique_ptr<IComandoClinica> comando) {
        comando->ejecutar();
        pilaUndo_.push(move(comando));
    }

    bool puedeDeshacer() const noexcept {
        return !pilaUndo_.empty();
    }

    string deshacerUltimo() {
        if (pilaUndo_.empty()) {
            return "";
        }
        auto cmd = move(pilaUndo_.top());
        pilaUndo_.pop();
        const string desc = cmd->descripcion();
        cmd->deshacer();
        return desc;
    }

    size_t cantidadPendiente() const noexcept {
        return pilaUndo_.size();
    }

    void limpiar() {
        while (!pilaUndo_.empty()) {
            pilaUndo_.pop();
        }
    }

private:
    stack<unique_ptr<IComandoClinica>> pilaUndo_;
};
