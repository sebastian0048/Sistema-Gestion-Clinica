#pragma once

#include "controller/IClinicaService.hpp"
#include "storage/IClinicaRepository.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

// Capa Modelo (MVC): concentra las entidades, las reglas y logica de negocio,
// el acceso a los datos mediante IClinicaRepository y la notificacion a observadores.
class ClinicaModel {
public:
    explicit ClinicaModel(unique_ptr<IClinicaRepository> repositorio);

    string nombreMotorDatos() const { return repo_->nombreMotor(); }
    void establecerUsuarioActivo(const string& username) { usuarioActivo_ = username; }
    const string& usuarioActivo() const noexcept { return usuarioActivo_; }

    void agregarObservador(IClinicaObserver* observador);
    void quitarObservador(IClinicaObserver* observador);
    void registrarEventoSeguridad(const string& usuario,
                                  const string& accion,
                                  const string& detalle);
    void notificarCambio(const string& accion, const string& detalle);

    // Autenticacion y usuarios
    bool requiereConfiguracionInicial() const;
    Usuario configurarAdministradorInicial(const string& username,
                                           const string& nombreCompleto,
                                           const string& passwordPlano);
    optional<Usuario> autenticar(const string& username, const string& passwordPlano);
    vector<Usuario> listarUsuarios() const;
    Usuario registrarUsuario(const string& username,
                             const string& nombreCompleto,
                             const string& passwordPlano,
                             RolUsuario rol);
    void cambiarEstadoUsuario(int usuarioId, bool activo);
    void cambiarPasswordPropia(const string& passwordActual, const string& passwordNueva);
    vector<AuditoriaEntry> listarAuditoria() const;

    // Consultas (reglas de negocio, estados, tarifas y persistencia)
    vector<Consulta> listarConsultas() const;
    optional<Consulta> obtenerConsulta(int id) const;
    vector<Consulta> filtrarConsultas(const FiltroConsultas& filtro) const;
    Consulta prepararNuevaConsulta(int pacienteId,
                                   int medicoId,
                                   double montoBase,
                                   const OpcionesTarifa& opcionesTarifa,
                                   const string& observaciones) const;
    Consulta prepararActualizacionConsulta(int consultaId,
                                           int medicoId,
                                           double montoBase,
                                           const OpcionesTarifa& opcionesTarifa,
                                           const string& observaciones) const;
    Consulta prepararCambioEstado(int consultaId, EstadoConsulta nuevoEstado) const;
    Consulta guardarConsultaDirecta(const Consulta& consulta);
    void actualizarConsultaDirecta(const Consulta& consulta);
    bool eliminarConsultaDirecta(int consultaId);

    // Pacientes
    vector<Paciente> listarPacientes() const;
    Paciente registrarPaciente(const string& dni,
                               const string& nombre,
                               const string& fechaNacimiento,
                               const string& telefono,
                               const string& correo);
    void actualizarPaciente(const Paciente& paciente);
    bool eliminarPaciente(int pacienteId);
    vector<Consulta> historialPaciente(int pacienteId) const;

    // Medicos
    vector<Medico> listarMedicos() const;
    Medico registrarMedico(const string& cmp,
                           const string& nombre,
                           const string& especialidad);
    void actualizarMedico(const Medico& medico);
    bool eliminarMedico(int medicoId);
    vector<Consulta> consultasPorMedico(int medicoId) const;

    // Caja y reportes
    ResumenCaja obtenerResumenCaja() const;
    void exportarReporteCsv(const fs::path& rutaDestino) const;
    void exportarReporteHtml(const fs::path& rutaDestino) const;

    static string formatearMonto(double monto);

private:
    void inicializarDatosBase();
    static string fechaHoraActual();
    static string escaparHtml(const string& texto);
    static bool estaVacio(const string& texto);
    static bool contieneSinMayusculas(const string& texto, const string& patron);

    unique_ptr<IClinicaRepository> repo_;
    vector<IClinicaObserver*> observadores_;
    string usuarioActivo_ = "sistema";
};
