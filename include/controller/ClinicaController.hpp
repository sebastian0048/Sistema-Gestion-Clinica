#pragma once

#include "command/ConsultaCommand.hpp"
#include "controller/IClinicaService.hpp"
#include "model/ClinicaModel.hpp"
#include "storage/IClinicaRepository.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

// Capa Controlador (MVC): coordina las interacciones entre la Vista y el ClinicaModel,
// y gestiona el historial de comandos reversibles (Command / Deshacer).
class ClinicaController final : public IClinicaService {
public:
    explicit ClinicaController(shared_ptr<ClinicaModel> modelo);
    explicit ClinicaController(unique_ptr<IClinicaRepository> repositorio);

    string nombreMotorPersistencia() const override { return modelo_->nombreMotorDatos(); }

    void establecerUsuarioActivo(const string& username) { modelo_->establecerUsuarioActivo(username); }
    void limpiarHistorialComandos() { historial_.limpiar(); }
    void registrarEventoSeguridad(const string& usuario,
                                  const string& accion,
                                  const string& detalle);
    bool requiereConfiguracionInicial() const { return modelo_->requiereConfiguracionInicial(); }
    Usuario configurarAdministradorInicial(const string& username,
                                           const string& nombreCompleto,
                                           const string& passwordPlano) {
        return modelo_->configurarAdministradorInicial(username, nombreCompleto, passwordPlano);
    }
    optional<Usuario> autenticar(const string& username, const string& passwordPlano);

    void agregarObservador(IClinicaObserver* observador) override;
    void quitarObservador(IClinicaObserver* observador) override;

    vector<Consulta> listarConsultas() const override;
    vector<Consulta> filtrarConsultas(const FiltroConsultas& filtro) const override;
    Consulta registrarConsulta(int pacienteId,
                               int medicoId,
                               double montoBase,
                               const OpcionesTarifa& opcionesTarifa,
                               const string& observaciones) override;
    Consulta actualizarConsulta(int consultaId,
                                int medicoId,
                                double montoBase,
                                const OpcionesTarifa& opcionesTarifa,
                                const string& observaciones) override;
    Consulta cambiarEstadoConsulta(int consultaId, EstadoConsulta nuevoEstado) override;
    bool eliminarConsulta(int consultaId) override;
    bool puedeDeshacer() const override { return historial_.puedeDeshacer(); }
    string deshacerUltimaOperacion() override;

    vector<Paciente> listarPacientes() const override;
    Paciente registrarPaciente(const string& dni,
                               const string& nombre,
                               const string& fechaNacimiento,
                               const string& telefono,
                               const string& correo) override;
    void actualizarPaciente(const Paciente& paciente) override;
    bool eliminarPaciente(int pacienteId) override;
    vector<Consulta> historialPaciente(int pacienteId) const override;

    vector<Medico> listarMedicos() const override;
    Medico registrarMedico(const string& cmp,
                           const string& nombre,
                           const string& especialidad) override;
    void actualizarMedico(const Medico& medico) override;
    bool eliminarMedico(int medicoId) override;
    vector<Consulta> consultasPorMedico(int medicoId) const override;

    ResumenCaja obtenerResumenCaja() const override;
    void exportarReporteCsv(const fs::path& rutaDestino) const override;
    void exportarReporteHtml(const fs::path& rutaDestino) const override;

    vector<Usuario> listarUsuarios() const override;
    Usuario registrarUsuario(const string& username,
                             const string& nombreCompleto,
                             const string& passwordPlano,
                             RolUsuario rol) override;
    void cambiarEstadoUsuario(int usuarioId, bool activo) override;
    void cambiarPasswordPropia(const string& passwordActual,
                               const string& passwordNueva) override;
    vector<AuditoriaEntry> listarAuditoria() const override;

private:
    shared_ptr<ClinicaModel> modelo_;
    HistorialComandos historial_;
};
