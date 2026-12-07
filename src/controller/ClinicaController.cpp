#include "controller/ClinicaController.hpp"

#include <stdexcept>
#include <utility>

using namespace std;
namespace fs = filesystem;

namespace {

class RegistrarConsultaCmd final : public IComandoClinica {
public:
    RegistrarConsultaCmd(ClinicaModel& modelo, Consulta consulta)
        : modelo_(modelo), consulta_(move(consulta)) {}

    void ejecutar() override {
        guardada_ = modelo_.guardarConsultaDirecta(consulta_);
    }

    void deshacer() override {
        if (guardada_.id > 0) {
            modelo_.eliminarConsultaDirecta(guardada_.id);
        }
    }

    string descripcion() const override {
        return "Registro de consulta #" + to_string(guardada_.id) + " - " + guardada_.pacienteNombre;
    }

    const Consulta& resultado() const { return guardada_; }

private:
    ClinicaModel& modelo_;
    Consulta consulta_;
    Consulta guardada_;
};

class ActualizarConsultaCmd final : public IComandoClinica {
public:
    ActualizarConsultaCmd(ClinicaModel& modelo, Consulta anterior, Consulta nueva)
        : modelo_(modelo), anterior_(move(anterior)), nueva_(move(nueva)) {}

    void ejecutar() override {
        modelo_.actualizarConsultaDirecta(nueva_);
    }

    void deshacer() override {
        modelo_.actualizarConsultaDirecta(anterior_);
    }

    string descripcion() const override {
        return "Actualización de consulta #" + to_string(nueva_.id);
    }

private:
    ClinicaModel& modelo_;
    Consulta anterior_;
    Consulta nueva_;
};

class EliminarConsultaCmd final : public IComandoClinica {
public:
    EliminarConsultaCmd(ClinicaModel& modelo, Consulta eliminada)
        : modelo_(modelo), eliminada_(move(eliminada)) {}

    void ejecutar() override {
        eliminadoOk_ = modelo_.eliminarConsultaDirecta(eliminada_.id);
    }

    void deshacer() override {
        if (eliminadoOk_) {
            modelo_.guardarConsultaDirecta(eliminada_);
        }
    }

    string descripcion() const override {
        return "Eliminación de consulta #" + to_string(eliminada_.id) + " - " + eliminada_.pacienteNombre;
    }

    bool ok() const { return eliminadoOk_; }

private:
    ClinicaModel& modelo_;
    Consulta eliminada_;
    bool eliminadoOk_ = false;
};

}  // namespace

ClinicaController::ClinicaController(shared_ptr<ClinicaModel> modelo)
    : modelo_(move(modelo)) {
    if (!modelo_) {
        throw invalid_argument("El modelo clínico no puede ser nulo.");
    }
}

ClinicaController::ClinicaController(unique_ptr<IClinicaRepository> repositorio)
    : modelo_(make_shared<ClinicaModel>(move(repositorio))) {}

void ClinicaController::registrarEventoSeguridad(const string& usuario,
                                                 const string& accion,
                                                 const string& detalle) {
    modelo_->registrarEventoSeguridad(usuario, accion, detalle);
}

optional<Usuario> ClinicaController::autenticar(const string& username,
                                                const string& passwordPlano) {
    return modelo_->autenticar(username, passwordPlano);
}

void ClinicaController::agregarObservador(IClinicaObserver* observador) {
    modelo_->agregarObservador(observador);
}

void ClinicaController::quitarObservador(IClinicaObserver* observador) {
    modelo_->quitarObservador(observador);
}

vector<Consulta> ClinicaController::listarConsultas() const {
    return modelo_->listarConsultas();
}

vector<Consulta> ClinicaController::filtrarConsultas(const FiltroConsultas& filtro) const {
    return modelo_->filtrarConsultas(filtro);
}

Consulta ClinicaController::registrarConsulta(int pacienteId,
                                              int medicoId,
                                              double montoBase,
                                              const OpcionesTarifa& opcionesTarifa,
                                              const string& observaciones) {
    const Consulta nueva = modelo_->prepararNuevaConsulta(
        pacienteId, medicoId, montoBase, opcionesTarifa, observaciones);
    auto cmd = make_unique<RegistrarConsultaCmd>(*modelo_, nueva);
    auto* rawPtr = cmd.get();
    historial_.ejecutarYGuardar(move(cmd));
    const Consulta guardada = rawPtr->resultado();

    modelo_->notificarCambio(
        "REGISTRAR_CONSULTA",
        "Consulta #" + to_string(guardada.id) + " - " + guardada.pacienteNombre +
            ", " + guardada.especialidad + ", S/ " + ClinicaModel::formatearMonto(guardada.montoFinal));
    return guardada;
}

Consulta ClinicaController::actualizarConsulta(int consultaId,
                                               int medicoId,
                                               double montoBase,
                                               const OpcionesTarifa& opcionesTarifa,
                                               const string& observaciones) {
    const auto anterior = modelo_->obtenerConsulta(consultaId);
    const Consulta actualizada = modelo_->prepararActualizacionConsulta(
        consultaId, medicoId, montoBase, opcionesTarifa, observaciones);
    historial_.ejecutarYGuardar(
        make_unique<ActualizarConsultaCmd>(*modelo_, *anterior, actualizada));

    modelo_->notificarCambio(
        "ACTUALIZAR_CONSULTA",
        "Consulta #" + to_string(consultaId) + " actualizada - " + actualizada.especialidad);
    return actualizada;
}

Consulta ClinicaController::cambiarEstadoConsulta(int consultaId, EstadoConsulta nuevoEstado) {
    const auto anterior = modelo_->obtenerConsulta(consultaId);
    const Consulta actualizada = modelo_->prepararCambioEstado(consultaId, nuevoEstado);
    if (anterior && anterior->estado == nuevoEstado) {
        return actualizada;
    }
    historial_.ejecutarYGuardar(
        make_unique<ActualizarConsultaCmd>(*modelo_, *anterior, actualizada));

    modelo_->notificarCambio(
        "CAMBIAR_ESTADO",
        "Consulta #" + to_string(consultaId) + ": " +
            estadoConsultaATexto(anterior->estado) + " -> " +
            estadoConsultaATexto(nuevoEstado));
    return actualizada;
}

bool ClinicaController::eliminarConsulta(int consultaId) {
    const auto existente = modelo_->obtenerConsulta(consultaId);
    if (!existente) {
        return false;
    }
    auto cmd = make_unique<EliminarConsultaCmd>(*modelo_, *existente);
    auto* rawPtr = cmd.get();
    historial_.ejecutarYGuardar(move(cmd));
    if (rawPtr->ok()) {
        modelo_->notificarCambio(
            "ELIMINAR_CONSULTA",
            "Consulta #" + to_string(consultaId) + " - " + existente->pacienteNombre + " eliminada");
        return true;
    }
    return false;
}

string ClinicaController::deshacerUltimaOperacion() {
    if (!historial_.puedeDeshacer()) {
        throw logic_error("No hay operaciones pendientes para deshacer.");
    }
    const string desc = historial_.deshacerUltimo();
    modelo_->notificarCambio("DESHACER", "Revertido: " + desc);
    return desc;
}

vector<Paciente> ClinicaController::listarPacientes() const {
    return modelo_->listarPacientes();
}

Paciente ClinicaController::registrarPaciente(const string& dni,
                                              const string& nombre,
                                              const string& fechaNacimiento,
                                              const string& telefono,
                                              const string& correo) {
    return modelo_->registrarPaciente(dni, nombre, fechaNacimiento, telefono, correo);
}

void ClinicaController::actualizarPaciente(const Paciente& paciente) {
    modelo_->actualizarPaciente(paciente);
}

bool ClinicaController::eliminarPaciente(int pacienteId) {
    return modelo_->eliminarPaciente(pacienteId);
}

vector<Consulta> ClinicaController::historialPaciente(int pacienteId) const {
    return modelo_->historialPaciente(pacienteId);
}

vector<Medico> ClinicaController::listarMedicos() const {
    return modelo_->listarMedicos();
}

Medico ClinicaController::registrarMedico(const string& cmp,
                                          const string& nombre,
                                          const string& especialidad) {
    return modelo_->registrarMedico(cmp, nombre, especialidad);
}

void ClinicaController::actualizarMedico(const Medico& medico) {
    modelo_->actualizarMedico(medico);
}

bool ClinicaController::eliminarMedico(int medicoId) {
    return modelo_->eliminarMedico(medicoId);
}

vector<Consulta> ClinicaController::consultasPorMedico(int medicoId) const {
    return modelo_->consultasPorMedico(medicoId);
}

ResumenCaja ClinicaController::obtenerResumenCaja() const {
    return modelo_->obtenerResumenCaja();
}

void ClinicaController::exportarReporteCsv(const fs::path& rutaDestino) const {
    modelo_->exportarReporteCsv(rutaDestino);
}

void ClinicaController::exportarReporteHtml(const fs::path& rutaDestino) const {
    modelo_->exportarReporteHtml(rutaDestino);
}

vector<Usuario> ClinicaController::listarUsuarios() const {
    return modelo_->listarUsuarios();
}

Usuario ClinicaController::registrarUsuario(const string& username,
                                            const string& nombreCompleto,
                                            const string& passwordPlano,
                                            RolUsuario rol) {
    return modelo_->registrarUsuario(username, nombreCompleto, passwordPlano, rol);
}

void ClinicaController::cambiarEstadoUsuario(int usuarioId, bool activo) {
    modelo_->cambiarEstadoUsuario(usuarioId, activo);
}

void ClinicaController::cambiarPasswordPropia(const string& passwordActual,
                                              const string& passwordNueva) {
    modelo_->cambiarPasswordPropia(passwordActual, passwordNueva);
}

vector<AuditoriaEntry> ClinicaController::listarAuditoria() const {
    return modelo_->listarAuditoria();
}
