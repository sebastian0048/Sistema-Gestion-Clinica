#include "storage/CsvClinicaRepository.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

using namespace std;
namespace fs = filesystem;

CsvClinicaRepository::CsvClinicaRepository(fs::path directorioDatos)
    : dir_(move(directorioDatos)),
      rutaConsultas_(dir_ / "consultas.csv"),
      rutaPacientes_(dir_ / "pacientes.csv"),
      rutaMedicos_(dir_ / "medicos.csv"),
      rutaUsuarios_(dir_ / "usuarios.csv"),
      rutaAuditoria_(dir_ / "auditoria.csv") {
    if (!dir_.empty()) {
        fs::create_directories(dir_);
    }
}

void CsvClinicaRepository::escribirAtomico(const fs::path& ruta,
                                           const string& contenido) {
    auto tmp = ruta;
    tmp += ".tmp";
    {
        ofstream out(tmp, ios::trunc | ios::binary);
        if (!out) {
            throw runtime_error("No se pudo crear el archivo temporal: " + tmp.string());
        }
        out.write(contenido.data(), static_cast<streamsize>(contenido.size()));
        out.flush();
        if (!out) {
            throw runtime_error("Error al escribir archivo temporal: " + tmp.string());
        }
    }
    fs::rename(tmp, ruta);
}

string CsvClinicaRepository::escaparCsv(const string& valor) {
    if (valor.find_first_of(",\"\r\n") == string::npos) {
        return valor;
    }
    string out = "\"";
    for (const char c : valor) {
        if (c == '"') {
            out += "\"\"";
        } else if (c == '\r' || c == '\n') {
            out += ' ';
        } else {
            out += c;
        }
    }
    out += '"';
    return out;
}

vector<string> CsvClinicaRepository::separarCsv(const string& linea) {
    vector<string> campos;
    string campo;
    bool entreComillas = false;
    for (size_t i = 0; i < linea.size(); ++i) {
        const char c = linea[i];
        if (entreComillas) {
            if (c == '"' && i + 1 < linea.size() && linea[i + 1] == '"') {
                campo += '"';
                ++i;
            } else if (c == '"') {
                entreComillas = false;
            } else {
                campo += c;
            }
        } else if (c == ',') {
            campos.push_back(move(campo));
            campo.clear();
        } else if (c == '"' && campo.empty()) {
            entreComillas = true;
        } else {
            campo += c;
        }
    }
    campos.push_back(move(campo));
    return campos;
}

int CsvClinicaRepository::parsearEntero(const string& texto) {
    int valor = 0;
    const auto res = from_chars(texto.data(), texto.data() + texto.size(), valor);
    if (res.ec != errc{} || res.ptr != texto.data() + texto.size()) {
        throw runtime_error("Entero CSV no valido: " + texto);
    }
    return valor;
}

double CsvClinicaRepository::parsearDouble(const string& texto) {
    istringstream iss(texto);
    double valor = 0.0;
    if (!(iss >> valor) || !isfinite(valor)) {
        throw runtime_error("Numero decimal CSV no valido: " + texto);
    }
    return valor;
}

vector<Consulta> CsvClinicaRepository::listarConsultas() const {
    if (!fs::exists(rutaConsultas_)) {
        return {};
    }
    ifstream in(rutaConsultas_);
    string linea;
    if (!getline(in, linea)) {
        return {};
    }
    vector<Consulta> lista;
    while (getline(in, linea)) {
        if (linea.empty()) continue;
        const auto c = separarCsv(linea);
        if (c.size() != 14) continue;
        Consulta item;
        item.id = parsearEntero(c[0]);
        item.fechaHora = c[1];
        item.pacienteId = parsearEntero(c[2]);
        item.pacienteDni = c[3];
        item.pacienteNombre = c[4];
        item.medicoId = parsearEntero(c[5]);
        item.medicoNombre = c[6];
        item.especialidad = c[7];
        item.aseguradora = c[8];
        item.modificadores = c[9];
        item.montoBase = parsearDouble(c[10]);
        item.montoFinal = parsearDouble(c[11]);
        item.estado = textoAEstadoConsulta(c[12]);
        item.observaciones = c[13];
        lista.push_back(move(item));
    }
    return lista;
}

void CsvClinicaRepository::guardarTodasConsultas(const vector<Consulta>& consultas) const {
    ostringstream out;
    out << "id,fecha_hora,paciente_id,paciente_dni,paciente_nombre,medico_id,medico_nombre,"
           "especialidad,aseguradora,modificadores,monto_base,monto_final,estado,observaciones\n";
    out << fixed << setprecision(2);
    for (const auto& q : consultas) {
        out << q.id << ','
            << escaparCsv(q.fechaHora) << ','
            << q.pacienteId << ','
            << escaparCsv(q.pacienteDni) << ','
            << escaparCsv(q.pacienteNombre) << ','
            << q.medicoId << ','
            << escaparCsv(q.medicoNombre) << ','
            << escaparCsv(q.especialidad) << ','
            << escaparCsv(q.aseguradora) << ','
            << escaparCsv(q.modificadores) << ','
            << q.montoBase << ','
            << q.montoFinal << ','
            << escaparCsv(estadoConsultaATexto(q.estado)) << ','
            << escaparCsv(q.observaciones) << '\n';
    }
    escribirAtomico(rutaConsultas_, out.str());
}

vector<Consulta> CsvClinicaRepository::listarConsultasPorPaciente(int pacienteId) const {
    vector<Consulta> res;
    for (const auto& c : listarConsultas()) {
        if (c.pacienteId == pacienteId) res.push_back(c);
    }
    return res;
}

vector<Consulta> CsvClinicaRepository::listarConsultasPorMedico(int medicoId) const {
    vector<Consulta> res;
    for (const auto& c : listarConsultas()) {
        if (c.medicoId == medicoId) res.push_back(c);
    }
    return res;
}

optional<Consulta> CsvClinicaRepository::obtenerConsulta(int id) const {
    for (const auto& c : listarConsultas()) {
        if (c.id == id) return c;
    }
    return nullopt;
}

Consulta CsvClinicaRepository::guardarConsulta(const Consulta& consulta) {
    auto lista = listarConsultas();
    Consulta nueva = consulta;
    if (nueva.id <= 0) {
        int maxId = 0;
        for (const auto& item : lista) maxId = max(maxId, item.id);
        nueva.id = maxId + 1;
    }
    lista.push_back(nueva);
    guardarTodasConsultas(lista);
    return nueva;
}

void CsvClinicaRepository::actualizarConsulta(const Consulta& consulta) {
    auto lista = listarConsultas();
    bool encontrada = false;
    for (auto& item : lista) {
        if (item.id == consulta.id) {
            item = consulta;
            encontrada = true;
            break;
        }
    }
    if (!encontrada) {
        throw runtime_error("No se encontro la consulta con ID " + to_string(consulta.id));
    }
    guardarTodasConsultas(lista);
}

bool CsvClinicaRepository::eliminarConsulta(int id) {
    auto lista = listarConsultas();
    const auto antes = lista.size();
    lista.erase(remove_if(lista.begin(), lista.end(),
                               [id](const Consulta& c) { return c.id == id; }),
                lista.end());
    if (lista.size() == antes) return false;
    guardarTodasConsultas(lista);
    return true;
}

vector<Paciente> CsvClinicaRepository::listarPacientes() const {
    if (!fs::exists(rutaPacientes_)) return {};
    ifstream in(rutaPacientes_);
    string linea;
    if (!getline(in, linea)) return {};
    vector<Paciente> lista;
    while (getline(in, linea)) {
        if (linea.empty()) continue;
        const auto c = separarCsv(linea);
        if (c.size() == 6) {
            lista.push_back(Paciente{parsearEntero(c[0]), c[1], c[2], c[3], c[4], c[5]});
        } else if (c.size() == 5) {
            lista.push_back(Paciente{parsearEntero(c[0]), c[1], c[2], "", c[3], c[4]});
        }
    }
    return lista;
}

void CsvClinicaRepository::guardarTodosPacientes(const vector<Paciente>& pacientes) const {
    ostringstream out;
    out << "id,dni,nombre,fecha_nacimiento,telefono,correo\n";
    for (const auto& p : pacientes) {
        out << p.id << ',' << escaparCsv(p.dni) << ',' << escaparCsv(p.nombre) << ','
            << escaparCsv(p.fechaNacimiento) << ',' << escaparCsv(p.telefono) << ','
            << escaparCsv(p.correo) << '\n';
    }
    escribirAtomico(rutaPacientes_, out.str());
}

optional<Paciente> CsvClinicaRepository::obtenerPacientePorId(int id) const {
    for (const auto& p : listarPacientes()) {
        if (p.id == id) return p;
    }
    return nullopt;
}

optional<Paciente> CsvClinicaRepository::obtenerPacientePorDni(const string& dni) const {
    for (const auto& p : listarPacientes()) {
        if (p.dni == dni) return p;
    }
    return nullopt;
}

Paciente CsvClinicaRepository::guardarPaciente(const Paciente& paciente) {
    auto lista = listarPacientes();
    for (const auto& p : lista) {
        if (p.dni == paciente.dni) {
            throw runtime_error("Ya existe un paciente registrado con DNI " + paciente.dni);
        }
    }
    int maxId = 0;
    for (const auto& p : lista) maxId = max(maxId, p.id);
    Paciente nuevo = paciente;
    nuevo.id = maxId + 1;
    lista.push_back(nuevo);
    guardarTodosPacientes(lista);
    return nuevo;
}

void CsvClinicaRepository::actualizarPaciente(const Paciente& paciente) {
    auto lista = listarPacientes();
    for (auto& p : lista) {
        if (p.id == paciente.id) {
            p = paciente;
            guardarTodosPacientes(lista);
            return;
        }
    }
    throw runtime_error("Paciente no encontrado.");
}

bool CsvClinicaRepository::eliminarPaciente(int id) {
    auto lista = listarPacientes();
    const auto antes = lista.size();
    lista.erase(remove_if(lista.begin(), lista.end(),
                               [id](const Paciente& p) { return p.id == id; }),
                lista.end());
    if (lista.size() == antes) return false;
    guardarTodosPacientes(lista);
    return true;
}

vector<Medico> CsvClinicaRepository::listarMedicos() const {
    if (!fs::exists(rutaMedicos_)) return {};
    ifstream in(rutaMedicos_);
    string linea;
    if (!getline(in, linea)) return {};
    vector<Medico> lista;
    while (getline(in, linea)) {
        if (linea.empty()) continue;
        const auto c = separarCsv(linea);
        if (c.size() != 4) continue;
        lista.push_back(Medico{parsearEntero(c[0]), c[1], c[2], c[3]});
    }
    return lista;
}

void CsvClinicaRepository::guardarTodosMedicos(const vector<Medico>& medicos) const {
    ostringstream out;
    out << "id,cmp,nombre,especialidad\n";
    for (const auto& m : medicos) {
        out << m.id << ',' << escaparCsv(m.cmp) << ',' << escaparCsv(m.nombre) << ','
            << escaparCsv(m.especialidad) << '\n';
    }
    escribirAtomico(rutaMedicos_, out.str());
}

optional<Medico> CsvClinicaRepository::obtenerMedicoPorId(int id) const {
    for (const auto& m : listarMedicos()) {
        if (m.id == id) return m;
    }
    return nullopt;
}

optional<Medico> CsvClinicaRepository::obtenerMedicoPorCmp(const string& cmp) const {
    for (const auto& m : listarMedicos()) {
        if (m.cmp == cmp) return m;
    }
    return nullopt;
}

Medico CsvClinicaRepository::guardarMedico(const Medico& medico) {
    auto lista = listarMedicos();
    for (const auto& m : lista) {
        if (m.cmp == medico.cmp) {
            throw runtime_error("Ya existe un médico registrado con CMP " + medico.cmp);
        }
    }
    int maxId = 0;
    for (const auto& m : lista) maxId = max(maxId, m.id);
    Medico nuevo = medico;
    nuevo.id = maxId + 1;
    lista.push_back(nuevo);
    guardarTodosMedicos(lista);
    return nuevo;
}

void CsvClinicaRepository::actualizarMedico(const Medico& medico) {
    auto lista = listarMedicos();
    for (auto& m : lista) {
        if (m.id == medico.id) {
            m = medico;
            guardarTodosMedicos(lista);
            return;
        }
    }
    throw runtime_error("Médico no encontrado.");
}

bool CsvClinicaRepository::eliminarMedico(int id) {
    auto lista = listarMedicos();
    const auto antes = lista.size();
    lista.erase(remove_if(lista.begin(), lista.end(),
                               [id](const Medico& m) { return m.id == id; }),
                lista.end());
    if (lista.size() == antes) return false;
    guardarTodosMedicos(lista);
    return true;
}

vector<Usuario> CsvClinicaRepository::listarUsuarios() const {
    if (!fs::exists(rutaUsuarios_)) return {};
    ifstream in(rutaUsuarios_);
    string linea;
    if (!getline(in, linea)) return {};
    vector<Usuario> lista;
    while (getline(in, linea)) {
        if (linea.empty()) continue;
        const auto c = separarCsv(linea);
        if (c.size() != 7) continue;
        Usuario u;
        u.id = parsearEntero(c[0]);
        u.username = c[1];
        u.nombreCompleto = c[2];
        u.passwordHash = c[3];
        u.salt = c[4];
        u.rol = textoARol(c[5]);
        u.activo = (c[6] == "1");
        lista.push_back(move(u));
    }
    return lista;
}

void CsvClinicaRepository::guardarTodosUsuarios(const vector<Usuario>& usuarios) const {
    ostringstream out;
    out << "id,username,nombre_completo,password_hash,salt,rol,activo\n";
    for (const auto& u : usuarios) {
        out << u.id << ',' << escaparCsv(u.username) << ',' << escaparCsv(u.nombreCompleto) << ','
            << escaparCsv(u.passwordHash) << ',' << escaparCsv(u.salt) << ','
            << escaparCsv(rolATexto(u.rol)) << ',' << (u.activo ? 1 : 0) << '\n';
    }
    escribirAtomico(rutaUsuarios_, out.str());
}

optional<Usuario> CsvClinicaRepository::obtenerUsuarioPorUsername(const string& username) const {
    for (const auto& u : listarUsuarios()) {
        if (u.username == username) return u;
    }
    return nullopt;
}

Usuario CsvClinicaRepository::guardarUsuario(const Usuario& usuario) {
    auto lista = listarUsuarios();
    for (const auto& u : lista) {
        if (u.username == usuario.username) {
            throw runtime_error("El usuario '" + usuario.username + "' ya existe.");
        }
    }
    int maxId = 0;
    for (const auto& u : lista) maxId = max(maxId, u.id);
    Usuario nuevo = usuario;
    nuevo.id = maxId + 1;
    lista.push_back(nuevo);
    guardarTodosUsuarios(lista);
    return nuevo;
}

void CsvClinicaRepository::actualizarEstadoUsuario(int id, bool activo) {
    auto lista = listarUsuarios();
    for (auto& u : lista) {
        if (u.id == id) {
            u.activo = activo;
            guardarTodosUsuarios(lista);
            return;
        }
    }
}

void CsvClinicaRepository::actualizarPasswordUsuario(int id,
                                                     const string& hash,
                                                     const string& salt) {
    auto lista = listarUsuarios();
    for (auto& u : lista) {
        if (u.id == id) {
            u.passwordHash = hash;
            u.salt = salt;
            guardarTodosUsuarios(lista);
            return;
        }
    }
}

vector<AuditoriaEntry> CsvClinicaRepository::listarAuditoria() const {
    if (!fs::exists(rutaAuditoria_)) return {};
    ifstream in(rutaAuditoria_);
    string linea;
    if (!getline(in, linea)) return {};
    vector<AuditoriaEntry> lista;
    while (getline(in, linea)) {
        if (linea.empty()) continue;
        const auto c = separarCsv(linea);
        if (c.size() != 5) continue;
        lista.push_back(AuditoriaEntry{parsearEntero(c[0]), c[1], c[2], c[3], c[4]});
    }
    reverse(lista.begin(), lista.end());
    return lista;
}

void CsvClinicaRepository::guardarTodaAuditoria(const vector<AuditoriaEntry>& entradas) const {
    ostringstream out;
    out << "id,fecha_hora,usuario,accion,detalle\n";
    for (const auto& e : entradas) {
        out << e.id << ',' << escaparCsv(e.fechaHora) << ',' << escaparCsv(e.usuario) << ','
            << escaparCsv(e.accion) << ',' << escaparCsv(e.detalle) << '\n';
    }
    escribirAtomico(rutaAuditoria_, out.str());
}

AuditoriaEntry CsvClinicaRepository::guardarAuditoria(const AuditoriaEntry& entrada) {
    auto lista = listarAuditoria();
    reverse(lista.begin(), lista.end());
    int maxId = 0;
    for (const auto& e : lista) maxId = max(maxId, e.id);
    AuditoriaEntry nueva = entrada;
    nueva.id = maxId + 1;
    lista.push_back(nueva);
    guardarTodaAuditoria(lista);
    return nueva;
}
