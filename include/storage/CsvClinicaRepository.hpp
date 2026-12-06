#pragma once

#include "storage/IClinicaRepository.hpp"

#include <filesystem>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

class CsvClinicaRepository final : public IClinicaRepository {
public:
    explicit CsvClinicaRepository(fs::path directorioDatos);

    string nombreMotor() const override { return "CSV"; }

    vector<Consulta> listarConsultas() const override;
    vector<Consulta> listarConsultasPorPaciente(int pacienteId) const override;
    vector<Consulta> listarConsultasPorMedico(int medicoId) const override;
    optional<Consulta> obtenerConsulta(int id) const override;
    Consulta guardarConsulta(const Consulta& consulta) override;
    void actualizarConsulta(const Consulta& consulta) override;
    bool eliminarConsulta(int id) override;

    vector<Paciente> listarPacientes() const override;
    optional<Paciente> obtenerPacientePorId(int id) const override;
    optional<Paciente> obtenerPacientePorDni(const string& dni) const override;
    Paciente guardarPaciente(const Paciente& paciente) override;
    void actualizarPaciente(const Paciente& paciente) override;
    bool eliminarPaciente(int id) override;

    vector<Medico> listarMedicos() const override;
    optional<Medico> obtenerMedicoPorId(int id) const override;
    optional<Medico> obtenerMedicoPorCmp(const string& cmp) const override;
    Medico guardarMedico(const Medico& medico) override;
    void actualizarMedico(const Medico& medico) override;
    bool eliminarMedico(int id) override;

    vector<Usuario> listarUsuarios() const override;
    optional<Usuario> obtenerUsuarioPorUsername(const string& username) const override;
    Usuario guardarUsuario(const Usuario& usuario) override;
    void actualizarEstadoUsuario(int id, bool activo) override;
    void actualizarPasswordUsuario(int id, const string& hash, const string& salt) override;

    vector<AuditoriaEntry> listarAuditoria() const override;
    AuditoriaEntry guardarAuditoria(const AuditoriaEntry& entrada) override;

private:
    void guardarTodasConsultas(const vector<Consulta>& consultas) const;
    void guardarTodosPacientes(const vector<Paciente>& pacientes) const;
    void guardarTodosMedicos(const vector<Medico>& medicos) const;
    void guardarTodosUsuarios(const vector<Usuario>& usuarios) const;
    void guardarTodaAuditoria(const vector<AuditoriaEntry>& entradas) const;

    static void escribirAtomico(const fs::path& ruta, const string& contenido);
    static string escaparCsv(const string& valor);
    static vector<string> separarCsv(const string& linea);
    static int parsearEntero(const string& texto);
    static double parsearDouble(const string& texto);

    fs::path dir_;
    fs::path rutaConsultas_;
    fs::path rutaPacientes_;
    fs::path rutaMedicos_;
    fs::path rutaUsuarios_;
    fs::path rutaAuditoria_;
};
