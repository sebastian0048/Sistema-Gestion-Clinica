#include "controller/ClinicaController.hpp"
#include "factory/RepositorioFactory.hpp"
#include "factory/TarifaStrategyFactory.hpp"
#include "model/Persona.hpp"
#include "storage/DemoDataSeeder.hpp"
#include "proxy/ClinicaControllerProxy.hpp"
#include "security/PasswordHasher.hpp"
#include "validation/ValidadorDatos.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
namespace fs = filesystem;

namespace {

int pruebasOk = 0;

void verificar(bool condicion, const string& mensaje) {
    if (!condicion) {
        throw runtime_error("FALLO: " + mensaje);
    }
    ++pruebasOk;
}

class ObservadorPrueba final : public IClinicaObserver {
public:
    void alCambiarClinica(const EventoClinica& evento) override {
        eventos.push_back(evento);
    }
    vector<EventoClinica> eventos;
};

void probarTarifasStrategyDecoratorFactory() {
    OpcionesTarifa op1{TipoSeguro::Particular, false, false, false};
    auto s1 = TarifaStrategyFactory::crear(op1);
    verificar(abs(s1->calcular(100.0) - 100.0) < 0.01, "Particular debe cobrar 100.00");

    OpcionesTarifa op2{TipoSeguro::SeguroPrivado, false, false, false};
    auto s2 = TarifaStrategyFactory::crear(op2);
    verificar(abs(s2->calcular(100.0) - 80.0) < 0.01, "Seguro privado debe cobrar 80.00");

    OpcionesTarifa op3{TipoSeguro::Sis, true, true, true};
    // Base 100 -> SIS 50 -> Adulto mayor (-10%) 45 -> Emergencia (+15%) 51.75 -> Lab (+25) 76.75
    auto s3 = TarifaStrategyFactory::crear(op3);
    verificar(abs(s3->calcular(100.0) - 76.75) < 0.01, "SIS + Decorators debe cobrar 76.75");
    verificar(s3->descripcionModificadores().find("Adulto mayor") != string::npos,
              "Descripcion de modificadores debe listar Adulto mayor");
    verificar(s3->descripcionModificadores().find("Emergencia") != string::npos,
              "Descripcion de modificadores debe listar Emergencia");
    verificar(s3->descripcionModificadores().find("Laboratorio") != string::npos,
              "Descripcion de modificadores debe listar Laboratorio");
}

void probarFlujoCompletoEnMotor(TipoPersistencia tipo, const fs::path& dir) {
    fs::remove_all(dir);
    {
    auto repo = RepositorioFactory::crear(tipo, dir);
    auto real = make_shared<ClinicaController>(move(repo));
    ClinicaControllerProxy proxy(real);

    ObservadorPrueba obs;
    proxy.agregarObservador(&obs);

    // 0. Primer arranque: sin usuarios hardcodeados; configurar administrador inicial y bloquear segundo intento
    verificar(proxy.requiereConfiguracionInicial(), "BD nueva debe requerir configuracion inicial");
    proxy.configurarAdministradorInicial("admin", "Administrador General", "admin123");
    verificar(!proxy.requiereConfiguracionInicial(), "Tras crear admin ya no requiere configuracion inicial");
    bool bloqueoSegundoSetup = false;
    try {
        proxy.configurarAdministradorInicial("otro", "Otro Admin", "Clave2026");
    } catch (const logic_error&) {
        bloqueoSegundoSetup = true;
    }
    verificar(bloqueoSegundoSetup, "No debe permitir ejecutar configuracion inicial dos veces");

    // Crear recepcionista usando sesion de admin y luego cerrar sesion para probar proxy sin sesion
    verificar(proxy.iniciarSesion("admin", "admin123"), "Login admin recien creado");
    proxy.registrarUsuario("recepcion", "Recepción Clínica", "recep123", RolUsuario::Recepcionista);
    proxy.cerrarSesion();

    // 1. Proxy bloquea sin sesion
    bool lanzoSinSesion = false;
    try {
        proxy.listarConsultas();
    } catch (const runtime_error&) {
        lanzoSinSesion = true;
    }
    verificar(lanzoSinSesion, "Proxy debe rechazar operaciones sin sesion");

    // 2. Login fallido y login exitoso como Recepcionista
    verificar(!proxy.iniciarSesion("recepcion", "incorrecta"), "Password invalido debe fallar");
    verificar(proxy.iniciarSesion("recepcion", "recep123"), "Login de recepcion debe funcionar");
    verificar(!proxy.esAdministrador(), "Recepcion no es Administrador");

    // 3. Registrar paciente y consulta
    const auto medicos = proxy.listarMedicos();
    verificar(!medicos.empty(), "Debe existir catalogo inicial de medicos");

    const auto pac = proxy.registrarPaciente("72819405", "Maria Quispe", "1992-05-14", "987654321", "maria@demo.pe");
    OpcionesTarifa op{TipoSeguro::SeguroPrivado, false, false, true};
    const auto c1 = proxy.registrarConsulta(pac.id, medicos.front().id, 100.0, op, "Control anual");
    verificar(c1.id > 0, "Consulta debe asignarse ID");

    // 3b. Bloqueo estricto de Pediatria para pacientes mayores de 18 anos
    int medicoPediatriaId = 0;
    for (const auto& m : medicos) {
        if (m.especialidad.find("Pediatr") != string::npos) {
            medicoPediatriaId = m.id;
            break;
        }
    }
    verificar(medicoPediatriaId > 0, "Debe existir medico de Pediatria");
    bool bloqueoPediatriaAdulto = false;
    try {
        proxy.registrarConsulta(pac.id, medicoPediatriaId, 90.0, op, "No permitido");
    } catch (const logic_error&) {
        bloqueoPediatriaAdulto = true;
    }
    verificar(bloqueoPediatriaAdulto, "Pediatria debe rechazar pacientes de 18 o mas anos");

    const auto nino = proxy.registrarPaciente("79112233", "Mateo Ramos", "2018-03-10", "987111222", "padres@demo.pe");
    const auto cPed = proxy.registrarConsulta(nino.id, medicoPediatriaId, 90.0, {TipoSeguro::Particular, false, false, false}, "Control nino");
    verificar(cPed.id > 0, "Pediatria debe permitir menores de 18 anos");
    proxy.deshacerUltimaOperacion();  // Limpia la consulta pediatrica para no alterar conteos siguientes
    verificar(abs(c1.montoFinal - 105.0) < 0.01, "Seguro privado 80 + Lab 25 = 105.00");
    verificar(c1.estado == EstadoConsulta::Programada, "Estado inicial debe ser Programada");

    // 4. Actualizar consulta (permitido en Programada)
    OpcionesTarifa opEdit{TipoSeguro::Sis, false, false, false};
    const auto cEdit = proxy.actualizarConsulta(c1.id, medicos.front().id, 120.0, opEdit, "Actualizado");
    verificar(abs(cEdit.montoFinal - 60.0) < 0.01, "SIS sobre 120 debe ser 60.00");

    // 5. Patron State: Programada -> Atendida (y luego no editable)
    const auto cAt = proxy.cambiarEstadoConsulta(c1.id, EstadoConsulta::Atendida);
    verificar(cAt.estado == EstadoConsulta::Atendida, "Debe pasar a Atendida");
    bool bloqueadoEditAtendida = false;
    try {
        proxy.actualizarConsulta(c1.id, medicos.front().id, 90.0, opEdit, "No debe dejar");
    } catch (const logic_error&) {
        bloqueadoEditAtendida = true;
    }
    verificar(bloqueadoEditAtendida, "No debe permitir editar una consulta Atendida");

    // 6. Proxy bloquea eliminar para Recepcionista
    bool bloqueadoEliminar = false;
    try {
        proxy.eliminarConsulta(c1.id);
    } catch (const runtime_error&) {
        bloqueadoEliminar = true;
    }
    verificar(bloqueadoEliminar, "Recepcionista no debe poder eliminar consultas");

    // 7. Command Undo revierte el cambio de estado Atendida -> Programada
    verificar(proxy.puedeDeshacer(), "Debe existir operacion en la pila Undo");
    proxy.deshacerUltimaOperacion();
    const auto consultasTrasUndo = proxy.listarConsultas();
    verificar(consultasTrasUndo.size() == 1 && consultasTrasUndo[0].estado == EstadoConsulta::Programada,
              "Undo debe restaurar estado Programada");

    // 8. Login como Administrador: puede eliminar, deshacer eliminacion, exportar y ver auditoria
    proxy.cerrarSesion();
    verificar(proxy.iniciarSesion("admin", "admin123"), "Login de admin debe funcionar");
    verificar(proxy.esAdministrador(), "Admin debe tener rol Administrador");

    verificar(proxy.eliminarConsulta(c1.id), "Admin debe poder eliminar consulta");
    verificar(proxy.listarConsultas().empty(), "No deben quedar consultas tras eliminar");

    proxy.deshacerUltimaOperacion();
    verificar(proxy.listarConsultas().size() == 1, "Undo de eliminacion debe restaurar la consulta");

    // 9. Filtros y reporte
    FiltroConsultas filtro;
    filtro.textoPacienteODni = "72819405";
    verificar(proxy.filtrarConsultas(filtro).size() == 1, "Filtro por DNI debe encontrar 1 consulta");

    const auto rutaHtml = dir / "reporte.html";
    proxy.exportarReporteHtml(rutaHtml);
    verificar(fs::exists(rutaHtml), "Debe generarse reporte HTML");

    // 10. Eliminar paciente: bloqueado para Recepcionista, bloqueado si tiene consultas, OK si no tiene
    const auto pacSinCitas = proxy.registrarPaciente("78901234", "Pedro Ruiz", "1990-02-11", "987000111", "pedro@demo.pe");
    bool bloqueoEliminarConCitas = false;
    try {
        proxy.eliminarPaciente(pac.id);
    } catch (const logic_error&) {
        bloqueoEliminarConCitas = true;
    }
    verificar(bloqueoEliminarConCitas, "No debe permitir eliminar paciente con consultas registradas");
    verificar(proxy.eliminarPaciente(pacSinCitas.id), "Admin debe poder eliminar paciente sin consultas");

    proxy.cerrarSesion();
    verificar(proxy.iniciarSesion("recepcion", "recep123"), "Login recepcion para probar permiso eliminar paciente");
    bool bloqueoRecepPac = false;
    try {
        proxy.eliminarPaciente(nino.id);
    } catch (const runtime_error&) {
        bloqueoRecepPac = true;
    }
    verificar(bloqueoRecepPac, "Recepcionista no debe poder eliminar pacientes");

    // 10b. Editar paciente: Recepcionista puede editar nombre (sincroniza consultas) pero NO cambiar DNI
    Paciente pacEditado = pac;
    pacEditado.nombre = "Maria Quispe Actualizada";
    proxy.actualizarPaciente(pacEditado);
    const auto histActualizado = proxy.historialPaciente(pac.id);
    verificar(!histActualizado.empty() && histActualizado[0].pacienteNombre == "Maria Quispe Actualizada",
              "Editar nombre de paciente debe sincronizarse en sus consultas");

    bool bloqueoDniRecep = false;
    try {
        Paciente intentoDni = pacEditado;
        intentoDni.dni = "77778888";
        proxy.actualizarPaciente(intentoDni);
    } catch (const runtime_error&) {
        bloqueoDniRecep = true;
    }
    verificar(bloqueoDniRecep, "Recepcionista no debe poder cambiar DNI al editar");

    proxy.cerrarSesion();
    verificar(proxy.iniciarSesion("admin", "admin123"), "Re-login admin para auditoria");

    // Admin si puede corregir el DNI y se sincroniza en consultas
    pacEditado.dni = "77778888";
    proxy.actualizarPaciente(pacEditado);
    verificar(proxy.historialPaciente(pac.id)[0].pacienteDni == "77778888",
              "Admin debe poder corregir DNI y sincronizar consultas");

    // 10c. Seguridad de sesion: Undo se limpia al cerrar sesion y Admin no puede desactivarse a si mismo
    bool bloqueoAutoDesactivar = false;
    try {
        proxy.cambiarEstadoUsuario(proxy.usuarioActual()->id, false);
    } catch (const logic_error&) {
        bloqueoAutoDesactivar = true;
    }
    verificar(bloqueoAutoDesactivar, "Admin no debe poder desactivar su propia cuenta activa");

    const auto uTemp = proxy.registrarUsuario("auxiliar", "Auxiliar Demo", "clave123", RolUsuario::Recepcionista);
    proxy.cambiarEstadoUsuario(uTemp.id, false);
    proxy.cerrarSesion();
    verificar(!proxy.iniciarSesion("auxiliar", "clave123"), "Usuario desactivado no debe poder iniciar sesion");
    verificar(proxy.iniciarSesion("admin", "admin123"), "Re-login admin");
    verificar(!proxy.puedeDeshacer(), "La pila Undo debe limpiarse al cerrar sesion");

    // 10d. CRUD de medicos: registrar, editar (sincroniza consultas), bloquear si tiene consultas, eliminar libre
    const auto medNuevo = proxy.registrarMedico("CMP-88001", "Dr. Tomas Vega", "Dermatología");
    verificar(medNuevo.id > 0, "Admin debe poder registrar medico");
    Medico medEdit = medNuevo;
    medEdit.nombre = "Dr. Tomas Vega Rios";
    proxy.actualizarMedico(medEdit);
    verificar(proxy.eliminarMedico(medNuevo.id), "Admin debe poder eliminar medico sin consultas");

    bool bloqueoEliminarMedConCitas = false;
    try {
        proxy.eliminarMedico(medicos.front().id);
    } catch (const logic_error&) {
        bloqueoEliminarMedConCitas = true;
    }
    verificar(bloqueoEliminarMedConCitas, "No debe permitir eliminar medico con consultas registradas");

    proxy.cerrarSesion();
    verificar(proxy.iniciarSesion("recepcion", "recep123"), "Login recepcion para probar bloqueo medicos");
    bool bloqueoMedRecep = false;
    try {
        proxy.registrarMedico("CMP-88002", "Dr. Bloqueado", "Neurología");
    } catch (const runtime_error&) {
        bloqueoMedRecep = true;
    }
    verificar(bloqueoMedRecep, "Recepcionista no debe poder registrar medicos");
    proxy.cerrarSesion();
    verificar(proxy.iniciarSesion("admin", "admin123"), "Re-login admin");

    // 11. Observer y auditoria
    verificar(!obs.eventos.empty(), "Observer debe recibir notificaciones");
    verificar(!proxy.listarAuditoria().empty(), "Auditoria persistida no debe estar vacia");
    }

    fs::remove_all(dir);
}

}  // namespace

void probarValidacionesDatos() {
    verificar(ValidadorDatos::esDniValido("72819405"), "DNI de 8 digitos debe ser valido");
    verificar(!ValidadorDatos::esDniValido("7281940"), "DNI de 7 digitos debe ser invalido");
    verificar(!ValidadorDatos::esDniValido("728194059"), "DNI de 9 digitos debe ser invalido");
    verificar(!ValidadorDatos::esDniValido("7281940A"), "DNI con letras debe ser invalido");

    verificar(ValidadorDatos::esTelefonoValido("987654321"), "Celular Peru 9 digitos valido");
    verificar(ValidadorDatos::esTelefonoValido("+51 987 654 321"), "Celular Peru +51 valido");
    verificar(ValidadorDatos::esTelefonoValido("+1 555-234-5678"), "Telefono internacional +1 valido");
    verificar(ValidadorDatos::esTelefonoValido("+34 612345678"), "Telefono internacional +34 valido");
    verificar(!ValidadorDatos::esTelefonoValido("+51 12345"), "Telefono +51 muy corto invalido");
    verificar(!ValidadorDatos::esTelefonoValido("98765abc1"), "Telefono con letras invalido");
    verificar(!ValidadorDatos::esTelefonoValido("12345"), "Telefono muy corto invalido");

    verificar(ValidadorDatos::esCorreoValido("ana.flores@clinica.pe"), "Correo valido");
    verificar(!ValidadorDatos::esCorreoValido("sin-arroba.pe"), "Correo sin arroba invalido");
    verificar(!ValidadorDatos::esCorreoValido("usuario@dominio"), "Correo sin TLD invalido");
    verificar(!ValidadorDatos::esCorreoValido("con espacios@correo.com"), "Correo con espacios invalido");

    verificar(ValidadorDatos::esFechaNacimientoValida("1995-04-12"), "Fecha valida");
    verificar(ValidadorDatos::esFechaNacimientoValida("2000-02-29"), "Bisiesto valido");
    verificar(!ValidadorDatos::esFechaNacimientoValida("2001-02-29"), "No bisiesto invalido");
    verificar(!ValidadorDatos::esFechaNacimientoValida("2099-01-01"), "Fecha futura invalida");
    verificar(ValidadorDatos::calcularEdadAnios("1960-01-15") >= 60, "Edad adulto mayor >= 60");

    verificar(ValidadorDatos::esUsernameValido("dr_carlos.01"), "Username valido");
    verificar(!ValidadorDatos::esUsernameValido("con espacio"), "Username con espacio invalido");
    verificar(!ValidadorDatos::esUsernameValido("ab"), "Username muy corto invalido");
    verificar(ValidadorDatos::esCmpValido("CMP-45102"), "CMP con prefijo valido");
    verificar(!ValidadorDatos::esCmpValido("CMP-12"), "CMP muy corto invalido");
    verificar(ValidadorDatos::esPasswordFuerte("Clinica2026"), "Password fuerte valido");
    verificar(!ValidadorDatos::esPasswordFuerte("sololetras"), "Password sin numeros invalido");
    verificar(!ValidadorDatos::esPasswordFuerte("abc12"), "Password corto invalido");
    verificar(ValidadorDatos::sanitizarCeldaCsv("=CMD|test") == "'=CMD|test", "CSV injection sanitizado");
    verificar(ValidadorDatos::contieneNormalizado("María Núñez Huamán", "maria"), "Busqueda ignora tilde en i");
    verificar(ValidadorDatos::contieneNormalizado("María Núñez Huamán", "nunez"), "Busqueda ignora ene y tilde");
    verificar(ValidadorDatos::contieneNormalizado("Sebastián Gutiérrez", "SEBASTIAN"), "Busqueda ignora mayusculas y tilde");
}

void probarPolimorfismoPersonaYPbkdf2() {
    Paciente p(1, "72819405", "Maria Quispe", "1992-05-14");
    Medico m(2, "CMP-45102", "Dra. Valeria Paredes", "Cardiología");
    const Persona* pBase = &p;
    const Persona* mBase = &m;
    verificar(pBase->tipoPersona() == "Paciente", "Polimorfismo tipoPersona Paciente");
    verificar(mBase->tipoPersona() == "Médico", "Polimorfismo tipoPersona Medico");
    verificar(pBase->identificador() == "DNI 72819405", "Identificador polimorfico Paciente");
    verificar(mBase->identificador() == "CMP-45102", "Identificador polimorfico Medico");
    verificar(mBase->resumen().find("Cardiología") != string::npos, "Resumen polimorfico Medico");

    const string sal = PasswordHasher::generarSal();
    const string hash = PasswordHasher::hashConSal("Segura2026", sal, 5000u);
    verificar(hash.rfind("pbkdf2$5000$", 0) == 0, "Hash debe usar formato PBKDF2");
    verificar(PasswordHasher::verificar("Segura2026", sal, hash), "Verificacion PBKDF2 correcta");
    verificar(!PasswordHasher::verificar("Incorrecta1", sal, hash), "Verificacion PBKDF2 rechaza error");
}

void probarSeguridadQA(const fs::path& dir) {
    fs::remove_all(dir);
    {
    auto repo = RepositorioFactory::crear(TipoPersistencia::Sqlite, dir);
    auto real = make_shared<ClinicaController>(move(repo));
    ClinicaControllerProxy proxy(real);
    proxy.configurarAdministradorInicial("admin", "Administrador General", "admin123");
    verificar(proxy.iniciarSesion("admin", "admin123"), "Login admin para crear recepcion");
    proxy.registrarUsuario("recepcion", "Recepción Clínica", "recep123", RolUsuario::Recepcionista);
    proxy.cerrarSesion();

    // 1. Fuerza bruta: 5 fallos bloquean la cuenta temporalmente
    for (int i = 0; i < 5; ++i) {
        verificar(!proxy.iniciarSesion("recepcion", "wrongpass"), "Intento fallido fuerza bruta");
    }
    verificar(proxy.estaBloqueado("recepcion"), "Cuenta recepcion debe quedar bloqueada tras 5 fallos");
    verificar(!proxy.iniciarSesion("recepcion", "recep123"), "Login correcto debe rechazarse mientras esta bloqueado");

    // 2. Login admin y cambio de contrasena propia
    verificar(proxy.iniciarSesion("admin", "admin123"), "Login admin ok");
    bool falloPassDebil = false;
    try {
        proxy.cambiarPasswordPropia("admin123", "debil");
    } catch (const invalid_argument&) {
        falloPassDebil = true;
    }
    verificar(falloPassDebil, "Debe rechazar cambio a contrasena debil");
    proxy.cambiarPasswordPropia("admin123", "AdminNuevo2026");
    proxy.cerrarSesion();
    verificar(!proxy.iniciarSesion("admin", "admin123"), "Contrasena antigua ya no debe funcionar");
    verificar(proxy.iniciarSesion("admin", "AdminNuevo2026"), "Nueva contrasena debe funcionar");

    // 3. Pruebas de abuso: SQL Injection, XSS en HTML y CSV Formula Injection
    const auto meds = proxy.listarMedicos();
    const auto pSql = proxy.registrarPaciente("71112222", "Ana'); DROP TABLE consultas; --", "1990-01-01", "", "");
    const auto pXss = proxy.registrarPaciente("73334444", "<script>alert(1)</script>", "1991-02-02", "", "");
    const auto pCsv = proxy.registrarPaciente("75556666", "=HYPERLINK(\"http://evil\")", "1993-03-03", "", "");

    proxy.registrarConsulta(pSql.id, meds[0].id, 100.0, {TipoSeguro::Particular, false, false, false}, "Test SQLi");
    proxy.registrarConsulta(pXss.id, meds[0].id, 100.0, {TipoSeguro::Particular, false, false, false}, "Test XSS");
    proxy.registrarConsulta(pCsv.id, meds[0].id, 100.0, {TipoSeguro::Particular, false, false, false}, "Test CSVi");
    verificar(proxy.listarConsultas().size() == 3, "SQL Injection no debe afectar tabla consultas");

    const auto rutaHtml = dir / "qa.html";
    proxy.exportarReporteHtml(rutaHtml);
    ifstream inHtml(rutaHtml);
    const string html((istreambuf_iterator<char>(inHtml)), istreambuf_iterator<char>());
    verificar(html.find("<script>") == string::npos && html.find("&lt;script&gt;") != string::npos,
              "Reporte HTML debe escapar etiquetas script (anti XSS)");

    const auto rutaCsv = dir / "qa.csv";
    proxy.exportarReporteCsv(rutaCsv);
    ifstream inCsv(rutaCsv);
    const string csv((istreambuf_iterator<char>(inCsv)), istreambuf_iterator<char>());
    verificar(csv.find("\"'=HYPERLINK") != string::npos,
              "Reporte CSV debe neutralizar formulas (anti CSV Injection)");

    // 4. Auditoria de eventos de seguridad
    bool tieneLoginOk = false, tieneLoginFail = false, tieneBloqueo = false, tieneLogout = false;
    for (const auto& a : proxy.listarAuditoria()) {
        if (a.accion == "LOGIN_EXITOSO") tieneLoginOk = true;
        if (a.accion == "LOGIN_FALLIDO") tieneLoginFail = true;
        if (a.accion == "LOGIN_BLOQUEADO") tieneBloqueo = true;
        if (a.accion == "LOGOUT") tieneLogout = true;
    }
    verificar(tieneLoginOk && tieneLoginFail && tieneBloqueo && tieneLogout,
              "Auditoria debe registrar LOGIN_EXITOSO, LOGIN_FALLIDO, LOGIN_BLOQUEADO y LOGOUT");
    }

    fs::remove_all(dir);
}

void probarDemoSeeder(TipoPersistencia tipo, const fs::path& dir) {
    fs::remove_all(dir);
    {
    auto repo = RepositorioFactory::crear(tipo, dir);
    ClinicaController ctrl(move(repo));
    DemoDataSeeder::poblarSiEstaVacio(ctrl);
    DemoDataSeeder::poblarSiEstaVacio(ctrl);  // Idempotencia: segunda llamada no duplica

    const auto meds = ctrl.listarMedicos();
    const auto pacs = ctrl.listarPacientes();
    verificar(meds.size() == 100, "Demo debe tener 100 medicos");
    verificar(pacs.size() == 100, "Demo debe tener 100 pacientes");
    set<string> nombresMedUnicos, nombresPacUnicos;
    for (const auto& m : meds) nombresMedUnicos.insert(m.nombre);
    for (const auto& p : pacs) nombresPacUnicos.insert(p.nombre);
    verificar(nombresMedUnicos.size() == 100, "Los 100 medicos deben tener nombres completos unicos");
    verificar(nombresPacUnicos.size() == 100, "Los 100 pacientes deben tener nombres completos unicos");
    verificar(ctrl.listarConsultas().size() == 100, "Demo debe tener 100 consultas");
    verificar(ctrl.listarUsuarios().size() == 10, "Demo debe tener 10 usuarios");
    verificar(ctrl.listarAuditoria().size() >= 300, "Demo debe generar auditoria");
    verificar(!ctrl.puedeDeshacer(), "Demo debe iniciar con pila Undo limpia");
    }
    fs::remove_all(dir);
}

int main() {
    try {
        probarValidacionesDatos();
        probarPolimorfismoPersonaYPbkdf2();
        probarTarifasStrategyDecoratorFactory();
        const auto baseTmp = fs::temp_directory_path() / "clinica_mvc_tests";
        probarFlujoCompletoEnMotor(TipoPersistencia::Sqlite, baseTmp / "sqlite");
        probarFlujoCompletoEnMotor(TipoPersistencia::Csv, baseTmp / "csv");
        probarDemoSeeder(TipoPersistencia::Sqlite, baseTmp / "demo_sqlite");
        probarDemoSeeder(TipoPersistencia::Csv, baseTmp / "demo_csv");
        probarSeguridadQA(baseTmp / "qa_sec");
        fs::remove_all(baseTmp);

        cout << "TODAS LAS PRUEBAS PASARON (" << pruebasOk << " verificaciones OK).\n";
        return 0;
    } catch (const exception& ex) {
        cerr << ex.what() << '\n';
        return 1;
    }
}
