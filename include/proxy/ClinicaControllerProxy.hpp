#pragma once

#include "controller/ClinicaController.hpp"
#include "controller/IClinicaService.hpp"

#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

using namespace std;
namespace fs = filesystem;

// Patron Proxy (Proteccion): intercepta cada llamada al controlador real para verificar
// sesion autenticada y permisos segun rol (Administrador vs Recepcionista).
class ClinicaControllerProxy final : public IClinicaService {
public:
    explicit ClinicaControllerProxy(shared_ptr<ClinicaController> real)
        : real_(move(real)) {
        if (!real_) {
            throw invalid_argument("El controlador real no puede ser nulo.");
        }
    }

    static constexpr int MAX_INTENTOS_FALLIDOS = 5;
    static constexpr int SEGUNDOS_BLOQUEO = 30;

    bool requiereConfiguracionInicial() const {
        return real_->requiereConfiguracionInicial();
    }

    Usuario configurarAdministradorInicial(const string& username,
                                           const string& nombreCompleto,
                                           const string& passwordPlano) {
        return real_->configurarAdministradorInicial(username, nombreCompleto, passwordPlano);
    }

    bool estaBloqueado(const string& username, int* segundosRestantesOut = nullptr) const {
        const auto it = bloqueoHasta_.find(username);
        if (it == bloqueoHasta_.end()) {
            return false;
        }
        const auto ahora = chrono::steady_clock::now();
        if (ahora < it->second) {
            if (segundosRestantesOut) {
                *segundosRestantesOut = static_cast<int>(
                    chrono::duration_cast<chrono::seconds>(it->second - ahora).count()) + 1;
            }
            return true;
        }
        return false;
    }

    bool iniciarSesion(const string& username, const string& passwordPlano) {
        int segRest = 0;
        if (estaBloqueado(username, &segRest)) {
            real_->registrarEventoSeguridad(
                username, "LOGIN_BLOQUEADO",
                "Intento rechazado por bloqueo temporal (" + to_string(segRest) + " s restantes)");
            return false;
        }
        auto usuario = real_->autenticar(username, passwordPlano);
        if (!usuario) {
            const int fallos = ++intentosFallidos_[username];
            real_->registrarEventoSeguridad(
                username, "LOGIN_FALLIDO",
                "Credenciales inválidas (intento " + to_string(fallos) + ")");
            if (fallos >= MAX_INTENTOS_FALLIDOS) {
                bloqueoHasta_[username] =
                    chrono::steady_clock::now() + chrono::seconds(SEGUNDOS_BLOQUEO);
                intentosFallidos_[username] = 0;
                real_->registrarEventoSeguridad(
                    username, "LOGIN_BLOQUEADO",
                    "Cuenta bloqueada temporalmente por " + to_string(SEGUNDOS_BLOQUEO) + " segundos");
            }
            return false;
        }
        intentosFallidos_.erase(username);
        bloqueoHasta_.erase(username);
        sesion_ = *usuario;
        real_->establecerUsuarioActivo(sesion_->username);
        real_->registrarEventoSeguridad(
            sesion_->username, "LOGIN_EXITOSO",
            "Inicio de sesión como " + rolATexto(sesion_->rol));
        return true;
    }

    void cerrarSesion() {
        if (sesion_.has_value()) {
            real_->registrarEventoSeguridad(sesion_->username, "LOGOUT", "Cierre de sesión");
        }
        sesion_.reset();
        real_->limpiarHistorialComandos();
        real_->establecerUsuarioActivo("sistema");
    }

    bool haySesionActiva() const noexcept { return sesion_.has_value(); }
    const optional<Usuario>& usuarioActual() const noexcept { return sesion_; }

    bool esAdministrador() const noexcept {
        return sesion_.has_value() && sesion_->rol == RolUsuario::Administrador;
    }

    string nombreMotorPersistencia() const override {
        return real_->nombreMotorPersistencia();
    }

    void agregarObservador(IClinicaObserver* observador) override {
        real_->agregarObservador(observador);
    }

    void quitarObservador(IClinicaObserver* observador) override {
        real_->quitarObservador(observador);
    }

    vector<Consulta> listarConsultas() const override {
        exigirSesion();
        return real_->listarConsultas();
    }

    vector<Consulta> filtrarConsultas(const FiltroConsultas& filtro) const override {
        exigirSesion();
        return real_->filtrarConsultas(filtro);
    }

    Consulta registrarConsulta(int pacienteId,
                               int medicoId,
                               double montoBase,
                               const OpcionesTarifa& opcionesTarifa,
                               const string& observaciones) override {
        exigirSesion();
        return real_->registrarConsulta(pacienteId, medicoId, montoBase, opcionesTarifa, observaciones);
    }

    Consulta actualizarConsulta(int consultaId,
                                int medicoId,
                                double montoBase,
                                const OpcionesTarifa& opcionesTarifa,
                                const string& observaciones) override {
        exigirSesion();
        return real_->actualizarConsulta(consultaId, medicoId, montoBase, opcionesTarifa, observaciones);
    }

    Consulta cambiarEstadoConsulta(int consultaId, EstadoConsulta nuevoEstado) override {
        exigirSesion();
        return real_->cambiarEstadoConsulta(consultaId, nuevoEstado);
    }

    bool eliminarConsulta(int consultaId) override {
        exigirAdministrador("eliminar consultas");
        return real_->eliminarConsulta(consultaId);
    }

    bool puedeDeshacer() const override {
        exigirSesion();
        return real_->puedeDeshacer();
    }

    string deshacerUltimaOperacion() override {
        exigirSesion();
        return real_->deshacerUltimaOperacion();
    }

    vector<Paciente> listarPacientes() const override {
        exigirSesion();
        return real_->listarPacientes();
    }

    Paciente registrarPaciente(const string& dni,
                               const string& nombre,
                               const string& fechaNacimiento,
                               const string& telefono,
                               const string& correo) override {
        exigirSesion();
        return real_->registrarPaciente(dni, nombre, fechaNacimiento, telefono, correo);
    }

    void actualizarPaciente(const Paciente& paciente) override {
        exigirSesion();
        if (!esAdministrador()) {
            for (const auto& p : real_->listarPacientes()) {
                if (p.id == paciente.id && p.dni != paciente.dni) {
                    throw runtime_error(
                        "Permiso denegado: solo un Administrador puede modificar el DNI de un paciente.");
                }
            }
        }
        real_->actualizarPaciente(paciente);
    }

    bool eliminarPaciente(int pacienteId) override {
        exigirAdministrador("eliminar pacientes");
        return real_->eliminarPaciente(pacienteId);
    }

    vector<Consulta> historialPaciente(int pacienteId) const override {
        exigirSesion();
        return real_->historialPaciente(pacienteId);
    }

    vector<Medico> listarMedicos() const override {
        exigirSesion();
        return real_->listarMedicos();
    }

    Medico registrarMedico(const string& cmp,
                           const string& nombre,
                           const string& especialidad) override {
        exigirAdministrador("registrar médicos");
        return real_->registrarMedico(cmp, nombre, especialidad);
    }

    void actualizarMedico(const Medico& medico) override {
        exigirAdministrador("actualizar médicos");
        real_->actualizarMedico(medico);
    }

    bool eliminarMedico(int medicoId) override {
        exigirAdministrador("eliminar médicos");
        return real_->eliminarMedico(medicoId);
    }

    vector<Consulta> consultasPorMedico(int medicoId) const override {
        exigirSesion();
        return real_->consultasPorMedico(medicoId);
    }

    ResumenCaja obtenerResumenCaja() const override {
        exigirSesion();
        return real_->obtenerResumenCaja();
    }

    void exportarReporteCsv(const fs::path& rutaDestino) const override {
        exigirAdministrador("exportar reportes CSV");
        real_->exportarReporteCsv(rutaDestino);
    }

    void exportarReporteHtml(const fs::path& rutaDestino) const override {
        exigirAdministrador("exportar reportes HTML");
        real_->exportarReporteHtml(rutaDestino);
    }

    vector<Usuario> listarUsuarios() const override {
        exigirAdministrador("listar usuarios");
        return real_->listarUsuarios();
    }

    Usuario registrarUsuario(const string& username,
                             const string& nombreCompleto,
                             const string& passwordPlano,
                             RolUsuario rol) override {
        exigirAdministrador("crear usuarios");
        return real_->registrarUsuario(username, nombreCompleto, passwordPlano, rol);
    }

    void cambiarEstadoUsuario(int usuarioId, bool activo) override {
        exigirAdministrador("modificar estado de usuarios");
        if (!activo && sesion_.has_value() && sesion_->id == usuarioId) {
            throw logic_error("No puede desactivar su propia cuenta mientras tiene la sesión activa.");
        }
        real_->cambiarEstadoUsuario(usuarioId, activo);
    }

    void cambiarPasswordPropia(const string& passwordActual,
                               const string& passwordNueva) override {
        exigirSesion();
        real_->cambiarPasswordPropia(passwordActual, passwordNueva);
    }

    vector<AuditoriaEntry> listarAuditoria() const override {
        exigirAdministrador("consultar la auditoria");
        return real_->listarAuditoria();
    }

private:
    void exigirSesion() const {
        if (!sesion_.has_value()) {
            throw runtime_error("Acceso denegado: debe iniciar sesion primero.");
        }
    }

    void exigirAdministrador(const string& accion) const {
        exigirSesion();
        if (sesion_->rol != RolUsuario::Administrador) {
            throw runtime_error("Permiso denegado: solo un Administrador puede " + accion + ".");
        }
    }

    shared_ptr<ClinicaController> real_;
    optional<Usuario> sesion_;
    map<string, int> intentosFallidos_;
    map<string, chrono::steady_clock::time_point> bloqueoHasta_;
};
