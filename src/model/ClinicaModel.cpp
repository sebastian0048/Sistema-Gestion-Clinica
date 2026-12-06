#include "model/ClinicaModel.hpp"

#include "security/PasswordHasher.hpp"
#include "validation/ValidadorDatos.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <utility>

using namespace std;
namespace fs = filesystem;

ClinicaModel::ClinicaModel(unique_ptr<IClinicaRepository> repositorio)
    : repo_(move(repositorio)) {
    if (!repo_) {
        throw invalid_argument("El repositorio de datos no puede ser nulo.");
    }
    inicializarDatosBase();
}

void ClinicaModel::inicializarDatosBase() {
    if (repo_->listarMedicos().empty()) {
        repo_->guardarMedico(Medico{0, "CMP-45102", "Dra. Valeria Paredes", "Cardiología"});
        repo_->guardarMedico(Medico{0, "CMP-51289", "Dr. Carlos Mendoza", "Medicina General"});
        repo_->guardarMedico(Medico{0, "CMP-60417", "Dra. Lucía Fernández", "Pediatría"});
        repo_->guardarMedico(Medico{0, "CMP-63920", "Dr. Jorge Salazar", "Traumatología"});
    }
}

bool ClinicaModel::requiereConfiguracionInicial() const {
    return repo_->listarUsuarios().empty();
}

Usuario ClinicaModel::configurarAdministradorInicial(const string& username,
                                                     const string& nombreCompleto,
                                                     const string& passwordPlano) {
    if (!requiereConfiguracionInicial()) {
        throw logic_error("El sistema ya cuenta con un administrador configurado.");
    }
    if (!ValidadorDatos::esUsernameValido(username)) {
        throw invalid_argument(
            "El nombre de usuario debe tener entre 3 y 32 caracteres sin espacios.");
    }
    if (estaVacio(nombreCompleto)) {
        throw invalid_argument("Ingrese el nombre completo del administrador.");
    }
    if (!ValidadorDatos::esPasswordFuerte(passwordPlano)) {
        throw invalid_argument(
            "La contraseña debe tener al menos 8 caracteres e incluir letras y números.");
    }
    Usuario u;
    u.username = username;
    u.nombreCompleto = nombreCompleto;
    u.salt = PasswordHasher::generarSal();
    u.passwordHash = PasswordHasher::hashConSal(passwordPlano, u.salt);
    u.rol = RolUsuario::Administrador;
    u.activo = true;
    const Usuario guardado = repo_->guardarUsuario(u);
    registrarEventoSeguridad(guardado.username, "CONFIGURACION_INICIAL",
                             "Administrador inicial creado: " + guardado.nombreCompleto);
    return guardado;
}

void ClinicaModel::agregarObservador(IClinicaObserver* observador) {
    if (!observador) return;
    if (find(observadores_.begin(), observadores_.end(), observador) == observadores_.end()) {
        observadores_.push_back(observador);
    }
}

void ClinicaModel::quitarObservador(IClinicaObserver* observador) {
    observadores_.erase(remove(observadores_.begin(), observadores_.end(), observador),
                        observadores_.end());
}

void ClinicaModel::registrarEventoSeguridad(const string& usuario,
                                            const string& accion,
                                            const string& detalle) {
    AuditoriaEntry entry;
    entry.fechaHora = fechaHoraActual();
    entry.usuario = usuario.empty() ? "anonimo" : usuario;
    entry.accion = accion;
    entry.detalle = detalle;
    repo_->guardarAuditoria(entry);
}

void ClinicaModel::notificarCambio(const string& accion, const string& detalle) {
    AuditoriaEntry entry;
    entry.fechaHora = fechaHoraActual();
    entry.usuario = usuarioActivo_;
    entry.accion = accion;
    entry.detalle = detalle;
    repo_->guardarAuditoria(entry);

    EventoClinica ev{accion, detalle, usuarioActivo_};
    for (auto* obs : observadores_) {
        if (obs) {
            obs->alCambiarClinica(ev);
        }
    }
}

string ClinicaModel::fechaHoraActual() {
    const tm tmLocal = ValidadorDatos::fechaHoyLocal();
    ostringstream oss;
    oss << put_time(&tmLocal, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

string ClinicaModel::formatearMonto(double monto) {
    ostringstream oss;
    oss.imbue(locale::classic());
    oss << fixed << setprecision(2) << monto;
    return oss.str();
}

string ClinicaModel::escaparHtml(const string& texto) {
    string out;
    out.reserve(texto.size());
    for (const char c : texto) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

bool ClinicaModel::estaVacio(const string& texto) {
    return texto.empty() ||
           all_of(texto.begin(), texto.end(),
                  [](unsigned char c) { return isspace(c) != 0; });
}

bool ClinicaModel::contieneSinMayusculas(const string& texto, const string& patron) {
    return ValidadorDatos::contieneNormalizado(texto, patron);
}

optional<Usuario> ClinicaModel::autenticar(const string& username, const string& passwordPlano) {
    auto usuario = repo_->obtenerUsuarioPorUsername(username);
    if (!usuario || !usuario->activo) {
        return nullopt;
    }
    if (!PasswordHasher::verificar(passwordPlano, usuario->salt, usuario->passwordHash)) {
        return nullopt;
    }
    if (PasswordHasher::esHashLegado(usuario->passwordHash)) {
        const string nuevaSal = PasswordHasher::generarSal();
        const string nuevoHash = PasswordHasher::hashConSal(passwordPlano, nuevaSal);
        repo_->actualizarPasswordUsuario(usuario->id, nuevoHash, nuevaSal);
        usuario->salt = nuevaSal;
        usuario->passwordHash = nuevoHash;
    }
    return usuario;
}

vector<Usuario> ClinicaModel::listarUsuarios() const {
    return repo_->listarUsuarios();
}

Usuario ClinicaModel::registrarUsuario(const string& username,
                                       const string& nombreCompleto,
                                       const string& passwordPlano,
                                       RolUsuario rol) {
    if (!ValidadorDatos::esUsernameValido(username)) {
        throw invalid_argument(
            "El nombre de usuario debe tener entre 3 y 32 caracteres sin espacios (letras, números, ., _ o -).");
    }
    if (estaVacio(nombreCompleto)) {
        throw invalid_argument("Ingrese el nombre completo del usuario.");
    }
    if (!ValidadorDatos::esPasswordFuerte(passwordPlano)) {
        throw invalid_argument(
            "La contraseña debe tener al menos 8 caracteres e incluir letras y números.");
    }
    Usuario u;
    u.username = username;
    u.nombreCompleto = nombreCompleto;
    u.salt = PasswordHasher::generarSal();
    u.passwordHash = PasswordHasher::hashConSal(passwordPlano, u.salt);
    u.rol = rol;
    u.activo = true;
    const Usuario guardado = repo_->guardarUsuario(u);
    notificarCambio("REGISTRAR_USUARIO", "Usuario " + guardado.username + " - " + rolATexto(guardado.rol));
    return guardado;
}

void ClinicaModel::cambiarEstadoUsuario(int usuarioId, bool activo) {
    repo_->actualizarEstadoUsuario(usuarioId, activo);
    notificarCambio("ACTUALIZAR_USUARIO",
                    "Usuario #" + to_string(usuarioId) + (activo ? " activado" : " desactivado"));
}

void ClinicaModel::cambiarPasswordPropia(const string& passwordActual, const string& passwordNueva) {
    auto usuario = repo_->obtenerUsuarioPorUsername(usuarioActivo_);
    if (!usuario || !usuario->activo) {
        throw runtime_error("No se encontró el usuario activo.");
    }
    if (!PasswordHasher::verificar(passwordActual, usuario->salt, usuario->passwordHash)) {
        throw invalid_argument("La contraseña actual es incorrecta.");
    }
    if (!ValidadorDatos::esPasswordFuerte(passwordNueva)) {
        throw invalid_argument(
            "La nueva contraseña debe tener al menos 8 caracteres e incluir letras y números.");
    }
    const string nuevaSal = PasswordHasher::generarSal();
    const string nuevoHash = PasswordHasher::hashConSal(passwordNueva, nuevaSal);
    repo_->actualizarPasswordUsuario(usuario->id, nuevoHash, nuevaSal);
    notificarCambio("CAMBIAR_PASSWORD", "Contraseña actualizada por " + usuario->username);
}

vector<AuditoriaEntry> ClinicaModel::listarAuditoria() const {
    return repo_->listarAuditoria();
}

vector<Consulta> ClinicaModel::listarConsultas() const {
    return repo_->listarConsultas();
}

optional<Consulta> ClinicaModel::obtenerConsulta(int id) const {
    return repo_->obtenerConsulta(id);
}

vector<Consulta> ClinicaModel::filtrarConsultas(const FiltroConsultas& filtro) const {
    const auto todas = repo_->listarConsultas();
    vector<Consulta> resultado;
    for (const auto& c : todas) {
        if (!filtro.textoPacienteODni.empty()) {
            const bool coincideNombre = contieneSinMayusculas(c.pacienteNombre, filtro.textoPacienteODni);
            const bool coincideDni = contieneSinMayusculas(c.pacienteDni, filtro.textoPacienteODni);
            if (!coincideNombre && !coincideDni) continue;
        }
        if (!filtro.especialidad.empty() && filtro.especialidad != "Todas") {
            if (!contieneSinMayusculas(c.especialidad, filtro.especialidad)) continue;
        }
        if (!filtro.aseguradora.empty() && filtro.aseguradora != "Todos") {
            if (!contieneSinMayusculas(c.aseguradora, filtro.aseguradora)) continue;
        }
        if (filtro.estado.has_value() && c.estado != *filtro.estado) {
            continue;
        }
        resultado.push_back(c);
    }
    return resultado;
}

Consulta ClinicaModel::prepararNuevaConsulta(int pacienteId,
                                             int medicoId,
                                             double montoBase,
                                             const OpcionesTarifa& opcionesTarifa,
                                             const string& observaciones) const {
    if (!isfinite(montoBase) || montoBase <= 0.0) {
        throw invalid_argument("La tarifa base debe ser un número mayor que cero.");
    }
    const auto paciente = repo_->obtenerPacientePorId(pacienteId);
    if (!paciente) {
        throw invalid_argument("El paciente seleccionado no existe.");
    }
    const auto medico = repo_->obtenerMedicoPorId(medicoId);
    if (!medico) {
        throw invalid_argument("El médico seleccionado no existe.");
    }
    if (contieneSinMayusculas(medico->especialidad, "Pediatr")) {
        const int edad = ValidadorDatos::calcularEdadAnios(paciente->fechaNacimiento);
        if (edad >= 18) {
            throw logic_error(
                "La especialidad de Pediatría atiende únicamente a pacientes menores de 18 años.");
        }
    }

    auto estrategia = TarifaStrategyFactory::crear(opcionesTarifa);
    const double montoFinal = round(estrategia->calcular(montoBase) * 100.0) / 100.0;
    if (!isfinite(montoFinal) || montoFinal < 0.0) {
        throw logic_error("La estrategia calculó un monto final inválido.");
    }

    Consulta consulta;
    consulta.fechaHora = fechaHoraActual();
    consulta.pacienteId = paciente->id;
    consulta.pacienteDni = paciente->dni;
    consulta.pacienteNombre = paciente->nombre;
    consulta.medicoId = medico->id;
    consulta.medicoNombre = medico->nombre;
    consulta.especialidad = medico->especialidad;
    consulta.aseguradora = estrategia->nombre();
    consulta.modificadores = estrategia->descripcionModificadores();
    consulta.montoBase = montoBase;
    consulta.montoFinal = montoFinal;
    consulta.estado = EstadoConsulta::Programada;
    consulta.observaciones = observaciones;
    return consulta;
}

Consulta ClinicaModel::prepararActualizacionConsulta(int consultaId,
                                                     int medicoId,
                                                     double montoBase,
                                                     const OpcionesTarifa& opcionesTarifa,
                                                     const string& observaciones) const {
    const auto existente = repo_->obtenerConsulta(consultaId);
    if (!existente) {
        throw invalid_argument("No se encontró la consulta #" + to_string(consultaId));
    }
    auto estadoActual = crearEstadoConsulta(existente->estado);
    if (!estadoActual->esEditable()) {
        throw logic_error("Solo se pueden editar consultas en estado Programada.");
    }
    if (!isfinite(montoBase) || montoBase <= 0.0) {
        throw invalid_argument("La tarifa base debe ser mayor que cero.");
    }
    const auto medico = repo_->obtenerMedicoPorId(medicoId);
    if (!medico) {
        throw invalid_argument("El médico seleccionado no existe.");
    }
    if (contieneSinMayusculas(medico->especialidad, "Pediatr")) {
        const auto pac = repo_->obtenerPacientePorId(existente->pacienteId);
        if (pac && ValidadorDatos::calcularEdadAnios(pac->fechaNacimiento) >= 18) {
            throw logic_error(
                "La especialidad de Pediatría atiende únicamente a pacientes menores de 18 años.");
        }
    }

    auto estrategia = TarifaStrategyFactory::crear(opcionesTarifa);
    const double montoFinal = round(estrategia->calcular(montoBase) * 100.0) / 100.0;

    Consulta actualizada = *existente;
    actualizada.medicoId = medico->id;
    actualizada.medicoNombre = medico->nombre;
    actualizada.especialidad = medico->especialidad;
    actualizada.aseguradora = estrategia->nombre();
    actualizada.modificadores = estrategia->descripcionModificadores();
    actualizada.montoBase = montoBase;
    actualizada.montoFinal = montoFinal;
    actualizada.observaciones = observaciones;
    return actualizada;
}

Consulta ClinicaModel::prepararCambioEstado(int consultaId, EstadoConsulta nuevoEstado) const {
    const auto existente = repo_->obtenerConsulta(consultaId);
    if (!existente) {
        throw invalid_argument("No se encontró la consulta #" + to_string(consultaId));
    }
    if (existente->estado == nuevoEstado) {
        return *existente;
    }
    auto estadoActual = crearEstadoConsulta(existente->estado);
    if (!estadoActual->puedeTransicionarA(nuevoEstado)) {
        throw logic_error("Transición de estado no permitida: " +
                          estadoConsultaATexto(existente->estado) + " -> " +
                          estadoConsultaATexto(nuevoEstado));
    }
    Consulta actualizada = *existente;
    actualizada.estado = nuevoEstado;
    return actualizada;
}

Consulta ClinicaModel::guardarConsultaDirecta(const Consulta& consulta) {
    return repo_->guardarConsulta(consulta);
}

void ClinicaModel::actualizarConsultaDirecta(const Consulta& consulta) {
    repo_->actualizarConsulta(consulta);
}

bool ClinicaModel::eliminarConsultaDirecta(int consultaId) {
    return repo_->eliminarConsulta(consultaId);
}

vector<Paciente> ClinicaModel::listarPacientes() const {
    return repo_->listarPacientes();
}

Paciente ClinicaModel::registrarPaciente(const string& dni,
                                         const string& nombre,
                                         const string& fechaNacimiento,
                                         const string& telefono,
                                         const string& correo) {
    if (!ValidadorDatos::esDniValido(dni)) {
        throw invalid_argument("El DNI debe contener exactamente 8 dígitos numéricos.");
    }
    if (estaVacio(nombre)) {
        throw invalid_argument("Ingrese el nombre completo del paciente.");
    }
    if (!ValidadorDatos::esFechaNacimientoValida(fechaNacimiento)) {
        throw invalid_argument(
            "La fecha de nacimiento debe ser válida en formato AAAA-MM-DD y no puede ser futura.");
    }
    if (!ValidadorDatos::esTelefonoValido(telefono)) {
        throw invalid_argument(
            "El teléfono no tiene un formato válido. Use 9 dígitos locales o prefijo internacional como +51 987654321.");
    }
    if (!ValidadorDatos::esCorreoValido(correo)) {
        throw invalid_argument("El correo electrónico no tiene un formato válido.");
    }
    Paciente p{0, dni, nombre, fechaNacimiento, telefono, correo};
    const Paciente guardado = repo_->guardarPaciente(p);
    notificarCambio("REGISTRAR_PACIENTE", "Paciente " + guardado.nombre + " - DNI " + guardado.dni);
    return guardado;
}

void ClinicaModel::actualizarPaciente(const Paciente& paciente) {
    if (paciente.id <= 0 || !ValidadorDatos::esDniValido(paciente.dni)) {
        throw invalid_argument("El DNI debe contener exactamente 8 dígitos numéricos.");
    }
    if (estaVacio(paciente.nombre)) {
        throw invalid_argument("Ingrese el nombre completo del paciente.");
    }
    if (!ValidadorDatos::esFechaNacimientoValida(paciente.fechaNacimiento)) {
        throw invalid_argument(
            "La fecha de nacimiento debe ser válida en formato AAAA-MM-DD y no puede ser futura.");
    }
    if (!ValidadorDatos::esTelefonoValido(paciente.telefono)) {
        throw invalid_argument(
            "El teléfono no tiene un formato válido. Use 9 dígitos locales o prefijo internacional como +51 987654321.");
    }
    if (!ValidadorDatos::esCorreoValido(paciente.correo)) {
        throw invalid_argument("El correo electrónico no tiene un formato válido.");
    }
    const auto otroConDni = repo_->obtenerPacientePorDni(paciente.dni);
    if (otroConDni && otroConDni->id != paciente.id) {
        throw invalid_argument("Ya existe otro paciente registrado con el DNI " + paciente.dni + ".");
    }
    repo_->actualizarPaciente(paciente);

    for (auto consulta : historialPaciente(paciente.id)) {
        if (consulta.pacienteNombre != paciente.nombre || consulta.pacienteDni != paciente.dni) {
            consulta.pacienteNombre = paciente.nombre;
            consulta.pacienteDni = paciente.dni;
            repo_->actualizarConsulta(consulta);
        }
    }

    notificarCambio("ACTUALIZAR_PACIENTE", "Paciente #" + to_string(paciente.id) + " - " + paciente.nombre);
}

bool ClinicaModel::eliminarPaciente(int pacienteId) {
    const auto existente = repo_->obtenerPacientePorId(pacienteId);
    if (!existente) {
        return false;
    }
    const auto consultas = historialPaciente(pacienteId);
    if (!consultas.empty()) {
        const size_t n = consultas.size();
        throw logic_error(
            "No se puede eliminar al paciente porque tiene " + to_string(n) +
            (n == 1 ? " consulta registrada" : " consultas registradas") + " en su historial.");
    }
    if (repo_->eliminarPaciente(pacienteId)) {
        notificarCambio("ELIMINAR_PACIENTE", "Paciente " + existente->nombre + " - DNI " + existente->dni);
        return true;
    }
    return false;
}

vector<Consulta> ClinicaModel::historialPaciente(int pacienteId) const {
    return repo_->listarConsultasPorPaciente(pacienteId);
}

vector<Medico> ClinicaModel::listarMedicos() const {
    return repo_->listarMedicos();
}

Medico ClinicaModel::registrarMedico(const string& cmp,
                                     const string& nombre,
                                     const string& especialidad) {
    if (!ValidadorDatos::esCmpValido(cmp)) {
        throw invalid_argument("El CMP debe tener formato válido, por ejemplo CMP-45102.");
    }
    if (estaVacio(nombre) || estaVacio(especialidad)) {
        throw invalid_argument("Nombre y especialidad son obligatorios.");
    }
    if (repo_->obtenerMedicoPorCmp(cmp).has_value()) {
        throw invalid_argument("Ya existe un médico registrado con el CMP " + cmp + ".");
    }
    const Medico guardado = repo_->guardarMedico(Medico{0, cmp, nombre, especialidad});
    notificarCambio("REGISTRAR_MEDICO", guardado.resumen());
    return guardado;
}

void ClinicaModel::actualizarMedico(const Medico& medico) {
    if (medico.id <= 0 || !ValidadorDatos::esCmpValido(medico.cmp)) {
        throw invalid_argument("El CMP debe tener formato válido, por ejemplo CMP-45102.");
    }
    if (estaVacio(medico.nombre) || estaVacio(medico.especialidad)) {
        throw invalid_argument("Nombre y especialidad son obligatorios.");
    }
    const auto otro = repo_->obtenerMedicoPorCmp(medico.cmp);
    if (otro && otro->id != medico.id) {
        throw invalid_argument("Ya existe otro médico registrado con el CMP " + medico.cmp + ".");
    }
    repo_->actualizarMedico(medico);

    for (auto c : consultasPorMedico(medico.id)) {
        if (c.medicoNombre != medico.nombre || c.especialidad != medico.especialidad) {
            c.medicoNombre = medico.nombre;
            c.especialidad = medico.especialidad;
            repo_->actualizarConsulta(c);
        }
    }

    notificarCambio("ACTUALIZAR_MEDICO", "Médico #" + to_string(medico.id) + " - " + medico.nombre);
}

bool ClinicaModel::eliminarMedico(int medicoId) {
    const auto existente = repo_->obtenerMedicoPorId(medicoId);
    if (!existente) {
        return false;
    }
    const auto consultas = consultasPorMedico(medicoId);
    if (!consultas.empty()) {
        const size_t n = consultas.size();
        throw logic_error(
            "No se puede eliminar al médico porque tiene " + to_string(n) +
            (n == 1 ? " consulta registrada" : " consultas registradas") + " en el sistema.");
    }
    if (repo_->eliminarMedico(medicoId)) {
        notificarCambio("ELIMINAR_MEDICO", existente->nombre + " - CMP " + existente->cmp);
        return true;
    }
    return false;
}

vector<Consulta> ClinicaModel::consultasPorMedico(int medicoId) const {
    return repo_->listarConsultasPorMedico(medicoId);
}

ResumenCaja ClinicaModel::obtenerResumenCaja() const {
    ResumenCaja r;
    const auto consultas = repo_->listarConsultas();
    r.totalConsultas = static_cast<int>(consultas.size());
    for (const auto& c : consultas) {
        switch (c.estado) {
            case EstadoConsulta::Programada:
                ++r.programadas;
                r.totalFacturado += c.montoFinal;
                r.montoPorSeguro[c.aseguradora] += c.montoFinal;
                break;
            case EstadoConsulta::Atendida:
                ++r.atendidas;
                r.totalFacturado += c.montoFinal;
                r.totalAtendido += c.montoFinal;
                r.montoPorSeguro[c.aseguradora] += c.montoFinal;
                break;
            case EstadoConsulta::Cancelada:
                ++r.canceladas;
                break;
        }
    }
    return r;
}

void ClinicaModel::exportarReporteCsv(const fs::path& rutaDestino) const {
    if (!rutaDestino.parent_path().empty()) {
        fs::create_directories(rutaDestino.parent_path());
    }
    ofstream out(rutaDestino, ios::trunc);
    if (!out) {
        throw runtime_error("No se pudo crear el archivo CSV en " + rutaDestino.string());
    }
    out << "ID,FechaHora,DNI,Paciente,Medico,Especialidad,Seguro,Adicionales,Base,Final,Estado\n";
    out << fixed << setprecision(2);
    auto esc = [](const string& v) {
        const string s = ValidadorDatos::sanitizarCeldaCsv(v);
        string r;
        for (const char ch : s) {
            if (ch == '"') r += "\"\"";
            else r.push_back(ch);
        }
        return r;
    };
    for (const auto& c : repo_->listarConsultas()) {
        out << c.id << ',' << c.fechaHora << ',' << esc(c.pacienteDni) << ",\"" << esc(c.pacienteNombre)
            << "\",\"" << esc(c.medicoNombre) << "\",\"" << esc(c.especialidad) << "\",\""
            << esc(c.aseguradora) << "\",\"" << esc(c.modificadores) << "\","
            << c.montoBase << ',' << c.montoFinal << ',' << estadoConsultaATexto(c.estado) << '\n';
    }
}

void ClinicaModel::exportarReporteHtml(const fs::path& rutaDestino) const {
    if (!rutaDestino.parent_path().empty()) {
        fs::create_directories(rutaDestino.parent_path());
    }
    ofstream out(rutaDestino, ios::trunc);
    if (!out) {
        throw runtime_error("No se pudo crear el reporte HTML en " + rutaDestino.string());
    }
    const auto resumen = obtenerResumenCaja();
    const auto consultas = repo_->listarConsultas();
    out << fixed << setprecision(2);
    out << "<!DOCTYPE html><html lang=\"es\"><head><meta charset=\"UTF-8\">"
           "<title>Reporte de Caja - Sistema de Gestión Clínica</title>"
           "<style>body{font-family:Segoe UI,Arial,sans-serif;margin:32px;color:#1e293b;background:#f8fafc;}"
           "h1{color:#0f172a;}table{width:100%;border-collapse:collapse;background:#fff;margin-top:16px;}"
           "th,td{padding:10px 12px;border:1px solid #cbd5e1;text-align:left;font-size:14px;}"
           "th{background:#0f4c5c;color:#fff;}.cards{display:flex;gap:16px;flex-wrap:wrap;}"
           ".card{background:#fff;border:1px solid #cbd5e1;border-radius:8px;padding:14px 18px;min-width:180px;}"
           ".card strong{display:block;font-size:20px;color:#0f4c5c;margin-top:4px;}</style></head><body>"
           "<h1>Reporte de Consultas y Cierre de Caja</h1>"
           "<p>Sistema de Gestión Clínica - Generado el " << fechaHoraActual() << "</p>"
           "<div class=\"cards\">"
           "<div class=\"card\">Total consultas<strong>" << resumen.totalConsultas << "</strong></div>"
           "<div class=\"card\">Programadas<strong>" << resumen.programadas << "</strong></div>"
           "<div class=\"card\">Atendidas<strong>" << resumen.atendidas << "</strong></div>"
           "<div class=\"card\">Canceladas<strong>" << resumen.canceladas << "</strong></div>"
           "<div class=\"card\">Facturado activo<strong>S/ " << resumen.totalFacturado << "</strong></div>"
           "</div><table><thead><tr><th>ID</th><th>Fecha</th><th>Paciente</th><th>Médico</th>"
           "<th>Especialidad</th><th>Seguro</th><th>Adicionales</th><th>Total S/</th><th>Estado</th>"
           "</tr></thead><tbody>";
    for (const auto& c : consultas) {
        out << "<tr><td>" << c.id << "</td><td>" << escaparHtml(c.fechaHora) << "</td><td>"
            << escaparHtml(c.pacienteNombre) << " - " << escaparHtml(c.pacienteDni) << "</td><td>"
            << escaparHtml(c.medicoNombre) << "</td><td>" << escaparHtml(c.especialidad) << "</td><td>"
            << escaparHtml(c.aseguradora) << "</td><td>" << escaparHtml(c.modificadores) << "</td><td>"
            << formatearMonto(c.montoFinal) << "</td><td>" << estadoConsultaATexto(c.estado) << "</td></tr>";
    }
    out << "</tbody></table></body></html>";
}
