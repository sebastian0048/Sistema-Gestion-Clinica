#include "storage/SqliteClinicaRepository.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

using namespace std;
namespace fs = filesystem;

namespace {

struct StmtDeleter {
    void operator()(sqlite3_stmt* stmt) const noexcept {
        if (stmt) {
            sqlite3_finalize(stmt);
        }
    }
};

using StmtPtr = unique_ptr<sqlite3_stmt, StmtDeleter>;

StmtPtr preparar(sqlite3* db, const char* sql) {
    sqlite3_stmt* raw = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &raw, nullptr) != SQLITE_OK) {
        throw runtime_error(string("Error SQLite al preparar consulta: ") + sqlite3_errmsg(db));
    }
    return StmtPtr(raw);
}

Consulta leerConsulta(sqlite3_stmt* stmt) {
    auto texto = [&](int col) -> string {
        const unsigned char* raw = sqlite3_column_text(stmt, col);
        return raw ? reinterpret_cast<const char*>(raw) : "";
    };
    Consulta c;
    c.id = sqlite3_column_int(stmt, 0);
    c.fechaHora = texto(1);
    c.pacienteId = sqlite3_column_int(stmt, 2);
    c.pacienteDni = texto(3);
    c.pacienteNombre = texto(4);
    c.medicoId = sqlite3_column_int(stmt, 5);
    c.medicoNombre = texto(6);
    c.especialidad = texto(7);
    c.aseguradora = texto(8);
    c.modificadores = texto(9);
    c.montoBase = sqlite3_column_double(stmt, 10);
    c.montoFinal = sqlite3_column_double(stmt, 11);
    c.estado = textoAEstadoConsulta(texto(12));
    c.observaciones = texto(13);
    return c;
}

}  // namespace

SqliteClinicaRepository::SqliteClinicaRepository(fs::path rutaDb)
    : rutaDb_(move(rutaDb)) {
    const auto parent = rutaDb_.parent_path();
    if (!parent.empty()) {
        fs::create_directories(parent);
    }
    if (sqlite3_open(rutaDb_.string().c_str(), &db_) != SQLITE_OK) {
        const string err = db_ ? sqlite3_errmsg(db_) : "error desconocido";
        if (db_) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
        throw runtime_error("No se pudo abrir la base de datos SQLite: " + err);
    }
    error_code permEc;
    fs::permissions(
        rutaDb_,
        fs::perms::owner_read | fs::perms::owner_write,
        fs::perm_options::replace,
        permEc);
    inicializarEsquema();
}

SqliteClinicaRepository::~SqliteClinicaRepository() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void SqliteClinicaRepository::ejecutarSql(const string& sql) const {
    char* errMsg = nullptr;
    const int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        const string msg = errMsg ? errMsg : sqlite3_errmsg(db_);
        if (errMsg) {
            sqlite3_free(errMsg);
        }
        throw runtime_error("Error SQLite: " + msg);
    }
}

string SqliteClinicaRepository::leerTexto(sqlite3_stmt* stmt, int col) {
    const unsigned char* raw = sqlite3_column_text(stmt, col);
    return raw ? reinterpret_cast<const char*>(raw) : "";
}

void SqliteClinicaRepository::inicializarEsquema() {
    ejecutarSql("PRAGMA foreign_keys = ON;");
    ejecutarSql("PRAGMA journal_mode = WAL;");
    ejecutarSql("PRAGMA busy_timeout = 5000;");
    ejecutarSql(R"SQL(
        CREATE TABLE IF NOT EXISTS usuarios (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            username TEXT NOT NULL UNIQUE,
            nombre_completo TEXT NOT NULL,
            password_hash TEXT NOT NULL,
            salt TEXT NOT NULL,
            rol TEXT NOT NULL CHECK (rol IN ('Administrador', 'Recepcionista')),
            activo INTEGER NOT NULL DEFAULT 1
        );

        CREATE TABLE IF NOT EXISTS pacientes (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            dni TEXT NOT NULL UNIQUE,
            nombre TEXT NOT NULL,
            fecha_nacimiento TEXT NOT NULL DEFAULT '',
            telefono TEXT NOT NULL DEFAULT '',
            correo TEXT NOT NULL DEFAULT ''
        );

        CREATE TABLE IF NOT EXISTS medicos (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            cmp TEXT NOT NULL UNIQUE,
            nombre TEXT NOT NULL,
            especialidad TEXT NOT NULL
        );

        CREATE TABLE IF NOT EXISTS consultas (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            fecha_hora TEXT NOT NULL,
            paciente_id INTEGER NOT NULL,
            paciente_dni TEXT NOT NULL,
            paciente_nombre TEXT NOT NULL,
            medico_id INTEGER NOT NULL,
            medico_nombre TEXT NOT NULL,
            especialidad TEXT NOT NULL,
            aseguradora TEXT NOT NULL,
            modificadores TEXT NOT NULL DEFAULT 'Ninguno',
            monto_base REAL NOT NULL CHECK (monto_base > 0),
            monto_final REAL NOT NULL CHECK (monto_final >= 0),
            estado TEXT NOT NULL CHECK (estado IN ('Programada', 'Atendida', 'Cancelada')),
            observaciones TEXT NOT NULL DEFAULT '',
            FOREIGN KEY (paciente_id) REFERENCES pacientes(id) ON DELETE RESTRICT,
            FOREIGN KEY (medico_id) REFERENCES medicos(id) ON DELETE RESTRICT
        );

        CREATE TABLE IF NOT EXISTS auditoria (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            fecha_hora TEXT NOT NULL,
            usuario TEXT NOT NULL,
            accion TEXT NOT NULL,
            detalle TEXT NOT NULL
        );

        CREATE INDEX IF NOT EXISTS idx_consultas_paciente ON consultas(paciente_nombre);
        CREATE INDEX IF NOT EXISTS idx_consultas_paciente_id ON consultas(paciente_id);
        CREATE INDEX IF NOT EXISTS idx_consultas_medico_id ON consultas(medico_id);
        CREATE INDEX IF NOT EXISTS idx_consultas_estado ON consultas(estado);
        CREATE INDEX IF NOT EXISTS idx_pacientes_dni ON pacientes(dni);
    )SQL");

    // Migraciones versionadas por PRAGMA user_version
    int version = 0;
    {
        auto stmt = preparar(db_, "PRAGMA user_version;");
        if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
            version = sqlite3_column_int(stmt.get(), 0);
        }
    }
    if (version < 2) {
        sqlite3_exec(db_, "ALTER TABLE pacientes ADD COLUMN fecha_nacimiento TEXT NOT NULL DEFAULT '';",
                     nullptr, nullptr, nullptr);
        ejecutarSql("CREATE INDEX IF NOT EXISTS idx_consultas_paciente_id ON consultas(paciente_id);");
        ejecutarSql("CREATE INDEX IF NOT EXISTS idx_consultas_medico_id ON consultas(medico_id);");
        ejecutarSql("PRAGMA user_version = 2;");
    }
}

vector<Consulta> SqliteClinicaRepository::listarConsultas() const {
    auto stmt = preparar(db_,
        "SELECT c.id, c.fecha_hora, c.paciente_id, p.dni, p.nombre, "
        "c.medico_id, m.nombre, m.especialidad, c.aseguradora, c.modificadores, "
        "c.monto_base, c.monto_final, c.estado, c.observaciones "
        "FROM consultas c "
        "JOIN pacientes p ON p.id = c.paciente_id "
        "JOIN medicos m ON m.id = c.medico_id "
        "ORDER BY c.id ASC;");
    vector<Consulta> lista;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        lista.push_back(leerConsulta(stmt.get()));
    }
    return lista;
}

vector<Consulta> SqliteClinicaRepository::listarConsultasPorPaciente(int pacienteId) const {
    auto stmt = preparar(db_,
        "SELECT c.id, c.fecha_hora, c.paciente_id, p.dni, p.nombre, "
        "c.medico_id, m.nombre, m.especialidad, c.aseguradora, c.modificadores, "
        "c.monto_base, c.monto_final, c.estado, c.observaciones "
        "FROM consultas c "
        "JOIN pacientes p ON p.id = c.paciente_id "
        "JOIN medicos m ON m.id = c.medico_id "
        "WHERE c.paciente_id = ? ORDER BY c.id ASC;");
    sqlite3_bind_int(stmt.get(), 1, pacienteId);
    vector<Consulta> lista;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        lista.push_back(leerConsulta(stmt.get()));
    }
    return lista;
}

vector<Consulta> SqliteClinicaRepository::listarConsultasPorMedico(int medicoId) const {
    auto stmt = preparar(db_,
        "SELECT c.id, c.fecha_hora, c.paciente_id, p.dni, p.nombre, "
        "c.medico_id, m.nombre, m.especialidad, c.aseguradora, c.modificadores, "
        "c.monto_base, c.monto_final, c.estado, c.observaciones "
        "FROM consultas c "
        "JOIN pacientes p ON p.id = c.paciente_id "
        "JOIN medicos m ON m.id = c.medico_id "
        "WHERE c.medico_id = ? ORDER BY c.id ASC;");
    sqlite3_bind_int(stmt.get(), 1, medicoId);
    vector<Consulta> lista;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        lista.push_back(leerConsulta(stmt.get()));
    }
    return lista;
}

optional<Consulta> SqliteClinicaRepository::obtenerConsulta(int id) const {
    auto stmt = preparar(db_,
        "SELECT c.id, c.fecha_hora, c.paciente_id, p.dni, p.nombre, "
        "c.medico_id, m.nombre, m.especialidad, c.aseguradora, c.modificadores, "
        "c.monto_base, c.monto_final, c.estado, c.observaciones "
        "FROM consultas c "
        "JOIN pacientes p ON p.id = c.paciente_id "
        "JOIN medicos m ON m.id = c.medico_id "
        "WHERE c.id = ?;");
    sqlite3_bind_int(stmt.get(), 1, id);
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        return leerConsulta(stmt.get());
    }
    return nullopt;
}

Consulta SqliteClinicaRepository::guardarConsulta(const Consulta& consulta) {
    Consulta resultado = consulta;
    if (consulta.id > 0) {
        auto stmt = preparar(db_,
            "INSERT INTO consultas (id, fecha_hora, paciente_id, paciente_dni, paciente_nombre, "
            "medico_id, medico_nombre, especialidad, aseguradora, modificadores, "
            "monto_base, monto_final, estado, observaciones) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
        sqlite3_bind_int(stmt.get(), 1, consulta.id);
        sqlite3_bind_text(stmt.get(), 2, consulta.fechaHora.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt.get(), 3, consulta.pacienteId);
        sqlite3_bind_text(stmt.get(), 4, consulta.pacienteDni.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 5, consulta.pacienteNombre.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt.get(), 6, consulta.medicoId);
        sqlite3_bind_text(stmt.get(), 7, consulta.medicoNombre.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 8, consulta.especialidad.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 9, consulta.aseguradora.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 10, consulta.modificadores.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmt.get(), 11, consulta.montoBase);
        sqlite3_bind_double(stmt.get(), 12, consulta.montoFinal);
        const string est = estadoConsultaATexto(consulta.estado);
        sqlite3_bind_text(stmt.get(), 13, est.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 14, consulta.observaciones.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
            throw runtime_error(string("Error al insertar consulta: ") + sqlite3_errmsg(db_));
        }
        return resultado;
    }

    auto stmt = preparar(db_,
        "INSERT INTO consultas (fecha_hora, paciente_id, paciente_dni, paciente_nombre, "
        "medico_id, medico_nombre, especialidad, aseguradora, modificadores, "
        "monto_base, monto_final, estado, observaciones) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
    sqlite3_bind_text(stmt.get(), 1, consulta.fechaHora.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 2, consulta.pacienteId);
    sqlite3_bind_text(stmt.get(), 3, consulta.pacienteDni.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 4, consulta.pacienteNombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 5, consulta.medicoId);
    sqlite3_bind_text(stmt.get(), 6, consulta.medicoNombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 7, consulta.especialidad.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 8, consulta.aseguradora.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 9, consulta.modificadores.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt.get(), 10, consulta.montoBase);
    sqlite3_bind_double(stmt.get(), 11, consulta.montoFinal);
    const string est = estadoConsultaATexto(consulta.estado);
    sqlite3_bind_text(stmt.get(), 12, est.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 13, consulta.observaciones.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al guardar consulta: ") + sqlite3_errmsg(db_));
    }
    resultado.id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return resultado;
}

void SqliteClinicaRepository::actualizarConsulta(const Consulta& consulta) {
    auto stmt = preparar(db_,
        "UPDATE consultas SET fecha_hora = ?, paciente_id = ?, paciente_dni = ?, paciente_nombre = ?, "
        "medico_id = ?, medico_nombre = ?, especialidad = ?, aseguradora = ?, modificadores = ?, "
        "monto_base = ?, monto_final = ?, estado = ?, observaciones = ? WHERE id = ?;");
    sqlite3_bind_text(stmt.get(), 1, consulta.fechaHora.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 2, consulta.pacienteId);
    sqlite3_bind_text(stmt.get(), 3, consulta.pacienteDni.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 4, consulta.pacienteNombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 5, consulta.medicoId);
    sqlite3_bind_text(stmt.get(), 6, consulta.medicoNombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 7, consulta.especialidad.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 8, consulta.aseguradora.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 9, consulta.modificadores.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt.get(), 10, consulta.montoBase);
    sqlite3_bind_double(stmt.get(), 11, consulta.montoFinal);
    const string est = estadoConsultaATexto(consulta.estado);
    sqlite3_bind_text(stmt.get(), 12, est.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 13, consulta.observaciones.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 14, consulta.id);

    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al actualizar consulta: ") + sqlite3_errmsg(db_));
    }
    if (sqlite3_changes(db_) == 0) {
        throw runtime_error("No se encontro la consulta con ID " + to_string(consulta.id));
    }
}

bool SqliteClinicaRepository::eliminarConsulta(int id) {
    auto stmt = preparar(db_, "DELETE FROM consultas WHERE id = ?;");
    sqlite3_bind_int(stmt.get(), 1, id);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al eliminar consulta: ") + sqlite3_errmsg(db_));
    }
    return sqlite3_changes(db_) > 0;
}

vector<Paciente> SqliteClinicaRepository::listarPacientes() const {
    auto stmt = preparar(db_,
        "SELECT id, dni, nombre, fecha_nacimiento, telefono, correo FROM pacientes ORDER BY id ASC;");
    vector<Paciente> lista;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Paciente p;
        p.id = sqlite3_column_int(stmt.get(), 0);
        p.dni = leerTexto(stmt.get(), 1);
        p.nombre = leerTexto(stmt.get(), 2);
        p.fechaNacimiento = leerTexto(stmt.get(), 3);
        p.telefono = leerTexto(stmt.get(), 4);
        p.correo = leerTexto(stmt.get(), 5);
        lista.push_back(move(p));
    }
    return lista;
}

optional<Paciente> SqliteClinicaRepository::obtenerPacientePorId(int id) const {
    auto stmt = preparar(db_,
        "SELECT id, dni, nombre, fecha_nacimiento, telefono, correo FROM pacientes WHERE id = ?;");
    sqlite3_bind_int(stmt.get(), 1, id);
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Paciente p;
        p.id = sqlite3_column_int(stmt.get(), 0);
        p.dni = leerTexto(stmt.get(), 1);
        p.nombre = leerTexto(stmt.get(), 2);
        p.fechaNacimiento = leerTexto(stmt.get(), 3);
        p.telefono = leerTexto(stmt.get(), 4);
        p.correo = leerTexto(stmt.get(), 5);
        return p;
    }
    return nullopt;
}

optional<Paciente> SqliteClinicaRepository::obtenerPacientePorDni(const string& dni) const {
    auto stmt = preparar(db_,
        "SELECT id, dni, nombre, fecha_nacimiento, telefono, correo FROM pacientes WHERE dni = ?;");
    sqlite3_bind_text(stmt.get(), 1, dni.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Paciente p;
        p.id = sqlite3_column_int(stmt.get(), 0);
        p.dni = leerTexto(stmt.get(), 1);
        p.nombre = leerTexto(stmt.get(), 2);
        p.fechaNacimiento = leerTexto(stmt.get(), 3);
        p.telefono = leerTexto(stmt.get(), 4);
        p.correo = leerTexto(stmt.get(), 5);
        return p;
    }
    return nullopt;
}

Paciente SqliteClinicaRepository::guardarPaciente(const Paciente& paciente) {
    auto stmt = preparar(db_,
        "INSERT INTO pacientes (dni, nombre, fecha_nacimiento, telefono, correo) VALUES (?, ?, ?, ?, ?);");
    sqlite3_bind_text(stmt.get(), 1, paciente.dni.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, paciente.nombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 3, paciente.fechaNacimiento.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 4, paciente.telefono.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 5, paciente.correo.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("No se pudo registrar el paciente. Verifique que el DNI no esté duplicado: ") +
                                 sqlite3_errmsg(db_));
    }
    Paciente res = paciente;
    res.id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return res;
}

void SqliteClinicaRepository::actualizarPaciente(const Paciente& paciente) {
    auto stmt = preparar(db_,
        "UPDATE pacientes SET dni = ?, nombre = ?, fecha_nacimiento = ?, telefono = ?, correo = ? WHERE id = ?;");
    sqlite3_bind_text(stmt.get(), 1, paciente.dni.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, paciente.nombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 3, paciente.fechaNacimiento.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 4, paciente.telefono.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 5, paciente.correo.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 6, paciente.id);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al actualizar paciente: ") + sqlite3_errmsg(db_));
    }
}

bool SqliteClinicaRepository::eliminarPaciente(int id) {
    auto stmt = preparar(db_, "DELETE FROM pacientes WHERE id = ?;");
    sqlite3_bind_int(stmt.get(), 1, id);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("No se pudo eliminar el paciente: ") + sqlite3_errmsg(db_));
    }
    return sqlite3_changes(db_) > 0;
}

vector<Medico> SqliteClinicaRepository::listarMedicos() const {
    auto stmt = preparar(db_, "SELECT id, cmp, nombre, especialidad FROM medicos ORDER BY id ASC;");
    vector<Medico> lista;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Medico m;
        m.id = sqlite3_column_int(stmt.get(), 0);
        m.cmp = leerTexto(stmt.get(), 1);
        m.nombre = leerTexto(stmt.get(), 2);
        m.especialidad = leerTexto(stmt.get(), 3);
        lista.push_back(move(m));
    }
    return lista;
}

optional<Medico> SqliteClinicaRepository::obtenerMedicoPorId(int id) const {
    auto stmt = preparar(db_, "SELECT id, cmp, nombre, especialidad FROM medicos WHERE id = ?;");
    sqlite3_bind_int(stmt.get(), 1, id);
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Medico m;
        m.id = sqlite3_column_int(stmt.get(), 0);
        m.cmp = leerTexto(stmt.get(), 1);
        m.nombre = leerTexto(stmt.get(), 2);
        m.especialidad = leerTexto(stmt.get(), 3);
        return m;
    }
    return nullopt;
}

optional<Medico> SqliteClinicaRepository::obtenerMedicoPorCmp(const string& cmp) const {
    auto stmt = preparar(db_, "SELECT id, cmp, nombre, especialidad FROM medicos WHERE cmp = ?;");
    sqlite3_bind_text(stmt.get(), 1, cmp.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Medico m;
        m.id = sqlite3_column_int(stmt.get(), 0);
        m.cmp = leerTexto(stmt.get(), 1);
        m.nombre = leerTexto(stmt.get(), 2);
        m.especialidad = leerTexto(stmt.get(), 3);
        return m;
    }
    return nullopt;
}

Medico SqliteClinicaRepository::guardarMedico(const Medico& medico) {
    auto stmt = preparar(db_,
        "INSERT INTO medicos (cmp, nombre, especialidad) VALUES (?, ?, ?);");
    sqlite3_bind_text(stmt.get(), 1, medico.cmp.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, medico.nombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 3, medico.especialidad.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("No se pudo guardar el médico. Verifique que el CMP no esté duplicado: ") +
                                 sqlite3_errmsg(db_));
    }
    Medico res = medico;
    res.id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return res;
}

void SqliteClinicaRepository::actualizarMedico(const Medico& medico) {
    auto stmt = preparar(db_,
        "UPDATE medicos SET cmp = ?, nombre = ?, especialidad = ? WHERE id = ?;");
    sqlite3_bind_text(stmt.get(), 1, medico.cmp.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, medico.nombre.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 3, medico.especialidad.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 4, medico.id);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al actualizar médico: ") + sqlite3_errmsg(db_));
    }
}

bool SqliteClinicaRepository::eliminarMedico(int id) {
    auto stmt = preparar(db_, "DELETE FROM medicos WHERE id = ?;");
    sqlite3_bind_int(stmt.get(), 1, id);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("No se pudo eliminar el médico: ") + sqlite3_errmsg(db_));
    }
    return sqlite3_changes(db_) > 0;
}

vector<Usuario> SqliteClinicaRepository::listarUsuarios() const {
    auto stmt = preparar(db_,
        "SELECT id, username, nombre_completo, password_hash, salt, rol, activo FROM usuarios ORDER BY id ASC;");
    vector<Usuario> lista;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Usuario u;
        u.id = sqlite3_column_int(stmt.get(), 0);
        u.username = leerTexto(stmt.get(), 1);
        u.nombreCompleto = leerTexto(stmt.get(), 2);
        u.passwordHash = leerTexto(stmt.get(), 3);
        u.salt = leerTexto(stmt.get(), 4);
        u.rol = textoARol(leerTexto(stmt.get(), 5));
        u.activo = sqlite3_column_int(stmt.get(), 6) != 0;
        lista.push_back(move(u));
    }
    return lista;
}

optional<Usuario> SqliteClinicaRepository::obtenerUsuarioPorUsername(const string& username) const {
    auto stmt = preparar(db_,
        "SELECT id, username, nombre_completo, password_hash, salt, rol, activo FROM usuarios WHERE username = ?;");
    sqlite3_bind_text(stmt.get(), 1, username.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        Usuario u;
        u.id = sqlite3_column_int(stmt.get(), 0);
        u.username = leerTexto(stmt.get(), 1);
        u.nombreCompleto = leerTexto(stmt.get(), 2);
        u.passwordHash = leerTexto(stmt.get(), 3);
        u.salt = leerTexto(stmt.get(), 4);
        u.rol = textoARol(leerTexto(stmt.get(), 5));
        u.activo = sqlite3_column_int(stmt.get(), 6) != 0;
        return u;
    }
    return nullopt;
}

Usuario SqliteClinicaRepository::guardarUsuario(const Usuario& usuario) {
    auto stmt = preparar(db_,
        "INSERT INTO usuarios (username, nombre_completo, password_hash, salt, rol, activo) "
        "VALUES (?, ?, ?, ?, ?, ?);");
    sqlite3_bind_text(stmt.get(), 1, usuario.username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, usuario.nombreCompleto.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 3, usuario.passwordHash.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 4, usuario.salt.c_str(), -1, SQLITE_TRANSIENT);
    const string rolTxt = rolATexto(usuario.rol);
    sqlite3_bind_text(stmt.get(), 5, rolTxt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 6, usuario.activo ? 1 : 0);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al guardar usuario: ") + sqlite3_errmsg(db_));
    }
    Usuario res = usuario;
    res.id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return res;
}

void SqliteClinicaRepository::actualizarEstadoUsuario(int id, bool activo) {
    auto stmt = preparar(db_, "UPDATE usuarios SET activo = ? WHERE id = ?;");
    sqlite3_bind_int(stmt.get(), 1, activo ? 1 : 0);
    sqlite3_bind_int(stmt.get(), 2, id);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al actualizar estado de usuario: ") + sqlite3_errmsg(db_));
    }
}

void SqliteClinicaRepository::actualizarPasswordUsuario(int id,
                                                        const string& hash,
                                                        const string& salt) {
    auto stmt = preparar(db_, "UPDATE usuarios SET password_hash = ?, salt = ? WHERE id = ?;");
    sqlite3_bind_text(stmt.get(), 1, hash.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, salt.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt.get(), 3, id);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al actualizar contraseña: ") + sqlite3_errmsg(db_));
    }
}

vector<AuditoriaEntry> SqliteClinicaRepository::listarAuditoria() const {
    auto stmt = preparar(db_,
        "SELECT id, fecha_hora, usuario, accion, detalle FROM auditoria ORDER BY id DESC;");
    vector<AuditoriaEntry> lista;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        AuditoriaEntry e;
        e.id = sqlite3_column_int(stmt.get(), 0);
        e.fechaHora = leerTexto(stmt.get(), 1);
        e.usuario = leerTexto(stmt.get(), 2);
        e.accion = leerTexto(stmt.get(), 3);
        e.detalle = leerTexto(stmt.get(), 4);
        lista.push_back(move(e));
    }
    return lista;
}

AuditoriaEntry SqliteClinicaRepository::guardarAuditoria(const AuditoriaEntry& entrada) {
    auto stmt = preparar(db_,
        "INSERT INTO auditoria (fecha_hora, usuario, accion, detalle) VALUES (?, ?, ?, ?);");
    sqlite3_bind_text(stmt.get(), 1, entrada.fechaHora.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, entrada.usuario.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 3, entrada.accion.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 4, entrada.detalle.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw runtime_error(string("Error al registrar auditoria: ") + sqlite3_errmsg(db_));
    }
    AuditoriaEntry res = entrada;
    res.id = static_cast<int>(sqlite3_last_insert_rowid(db_));
    return res;
}
