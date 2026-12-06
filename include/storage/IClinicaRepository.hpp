#pragma once

#include "model/AuditoriaEntry.hpp"
#include "model/Consulta.hpp"
#include "model/Medico.hpp"
#include "model/Paciente.hpp"
#include "model/Usuario.hpp"

#include <optional>
#include <string>
#include <vector>

using namespace std;

// Principio de Segregacion de Interfaces (ISP): contratos cohesivos por agregado.
class IConsultaRepository {
public:
    virtual ~IConsultaRepository() = default;
    virtual vector<Consulta> listarConsultas() const = 0;
    virtual vector<Consulta> listarConsultasPorPaciente(int pacienteId) const = 0;
    virtual vector<Consulta> listarConsultasPorMedico(int medicoId) const = 0;
    virtual optional<Consulta> obtenerConsulta(int id) const = 0;
    virtual Consulta guardarConsulta(const Consulta& consulta) = 0;
    virtual void actualizarConsulta(const Consulta& consulta) = 0;
    virtual bool eliminarConsulta(int id) = 0;
};

class IPacienteRepository {
public:
    virtual ~IPacienteRepository() = default;
    virtual vector<Paciente> listarPacientes() const = 0;
    virtual optional<Paciente> obtenerPacientePorId(int id) const = 0;
    virtual optional<Paciente> obtenerPacientePorDni(const string& dni) const = 0;
    virtual Paciente guardarPaciente(const Paciente& paciente) = 0;
    virtual void actualizarPaciente(const Paciente& paciente) = 0;
    virtual bool eliminarPaciente(int id) = 0;
};

class IMedicoRepository {
public:
    virtual ~IMedicoRepository() = default;
    virtual vector<Medico> listarMedicos() const = 0;
    virtual optional<Medico> obtenerMedicoPorId(int id) const = 0;
    virtual optional<Medico> obtenerMedicoPorCmp(const string& cmp) const = 0;
    virtual Medico guardarMedico(const Medico& medico) = 0;
    virtual void actualizarMedico(const Medico& medico) = 0;
    virtual bool eliminarMedico(int id) = 0;
};

class IUsuarioRepository {
public:
    virtual ~IUsuarioRepository() = default;
    virtual vector<Usuario> listarUsuarios() const = 0;
    virtual optional<Usuario> obtenerUsuarioPorUsername(const string& username) const = 0;
    virtual Usuario guardarUsuario(const Usuario& usuario) = 0;
    virtual void actualizarEstadoUsuario(int id, bool activo) = 0;
    virtual void actualizarPasswordUsuario(int id, const string& hash, const string& salt) = 0;
};

class IAuditoriaRepository {
public:
    virtual ~IAuditoriaRepository() = default;
    virtual vector<AuditoriaEntry> listarAuditoria() const = 0;
    virtual AuditoriaEntry guardarAuditoria(const AuditoriaEntry& entrada) = 0;
};

// Repositorio unificado que compone los 5 contratos para inyeccion en ClinicaController.
class IClinicaRepository : public IConsultaRepository,
                           public IPacienteRepository,
                           public IMedicoRepository,
                           public IUsuarioRepository,
                           public IAuditoriaRepository {
public:
    ~IClinicaRepository() override = default;
    virtual string nombreMotor() const = 0;
};
