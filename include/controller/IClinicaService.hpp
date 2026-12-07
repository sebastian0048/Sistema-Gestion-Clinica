#pragma once

#include "factory/TarifaStrategyFactory.hpp"
#include "model/AuditoriaEntry.hpp"
#include "model/Consulta.hpp"
#include "model/Medico.hpp"
#include "model/Paciente.hpp"
#include "model/Usuario.hpp"
#include "observer/IClinicaObserver.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

struct FiltroConsultas {
    string textoPacienteODni;
    string especialidad;
    string aseguradora;
    optional<EstadoConsulta> estado;
};

struct ResumenCaja {
    int totalConsultas = 0;
    int programadas = 0;
    int atendidas = 0;
    int canceladas = 0;
    double totalFacturado = 0.0;
    double totalAtendido = 0.0;
    map<string, double> montoPorSeguro;
};

// Interfaz comun del controlador para aplicar el patron Proxy de control de acceso.
class IClinicaService {
public:
    virtual ~IClinicaService() = default;

    virtual string nombreMotorPersistencia() const = 0;

    // Observadores
    virtual void agregarObservador(IClinicaObserver* observador) = 0;
    virtual void quitarObservador(IClinicaObserver* observador) = 0;

    // Consultas (CRUD + State + Command/Undo)
    virtual vector<Consulta> listarConsultas() const = 0;
    virtual vector<Consulta> filtrarConsultas(const FiltroConsultas& filtro) const = 0;
    virtual Consulta registrarConsulta(int pacienteId,
                                       int medicoId,
                                       double montoBase,
                                       const OpcionesTarifa& opcionesTarifa,
                                       const string& observaciones) = 0;
    virtual Consulta actualizarConsulta(int consultaId,
                                        int medicoId,
                                        double montoBase,
                                        const OpcionesTarifa& opcionesTarifa,
                                        const string& observaciones) = 0;
    virtual Consulta cambiarEstadoConsulta(int consultaId, EstadoConsulta nuevoEstado) = 0;
    virtual bool eliminarConsulta(int consultaId) = 0;
    virtual bool puedeDeshacer() const = 0;
    virtual string deshacerUltimaOperacion() = 0;

    // Pacientes y Medicos
    virtual vector<Paciente> listarPacientes() const = 0;
    virtual Paciente registrarPaciente(const string& dni,
                                       const string& nombre,
                                       const string& fechaNacimiento,
                                       const string& telefono,
                                       const string& correo) = 0;
    virtual void actualizarPaciente(const Paciente& paciente) = 0;
    virtual bool eliminarPaciente(int pacienteId) = 0;
    virtual vector<Consulta> historialPaciente(int pacienteId) const = 0;

    virtual vector<Medico> listarMedicos() const = 0;
    virtual Medico registrarMedico(const string& cmp,
                                   const string& nombre,
                                   const string& especialidad) = 0;
    virtual void actualizarMedico(const Medico& medico) = 0;
    virtual bool eliminarMedico(int medicoId) = 0;
    virtual vector<Consulta> consultasPorMedico(int medicoId) const = 0;

    // Caja y Reportes
    virtual ResumenCaja obtenerResumenCaja() const = 0;
    virtual void exportarReporteCsv(const fs::path& rutaDestino) const = 0;
    virtual void exportarReporteHtml(const fs::path& rutaDestino) const = 0;

    // Usuarios y Auditoria
    virtual vector<Usuario> listarUsuarios() const = 0;
    virtual Usuario registrarUsuario(const string& username,
                                     const string& nombreCompleto,
                                     const string& passwordPlano,
                                     RolUsuario rol) = 0;
    virtual void cambiarEstadoUsuario(int usuarioId, bool activo) = 0;
    virtual void cambiarPasswordPropia(const string& passwordActual,
                                       const string& passwordNueva) = 0;
    virtual vector<AuditoriaEntry> listarAuditoria() const = 0;
};
