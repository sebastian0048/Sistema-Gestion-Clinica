#pragma once

#include "storage/IClinicaRepository.hpp"

#include <filesystem>
#include <sqlite3.h>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

class SqliteClinicaRepository final : public IClinicaRepository {
public:
    explicit SqliteClinicaRepository(fs::path rutaDb);
    ~SqliteClinicaRepository() override;

    SqliteClinicaRepository(const SqliteClinicaRepository&) = delete;
    SqliteClinicaRepository& operator=(const SqliteClinicaRepository&) = delete;

    string nombreMotor() const override { return "SQLite3"; }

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
    void inicializarEsquema();
    void ejecutarSql(const string& sql) const;
    static string leerTexto(sqlite3_stmt* stmt, int col);

    fs::path rutaDb_;
    sqlite3* db_ = nullptr;
};
