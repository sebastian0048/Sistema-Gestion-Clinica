#include "controller/ClinicaController.hpp"
#include "factory/RepositorioFactory.hpp"
#include "storage/DemoDataSeeder.hpp"
#include "proxy/ClinicaControllerProxy.hpp"
#include "validation/ValidadorDatos.hpp"

#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <string>

using namespace std;
namespace fs = filesystem;

namespace {

string leerLinea(const string& prompt) {
    cout << prompt;
    string valor;
    if (!getline(cin, valor)) {
        throw runtime_error("Se cerro la entrada estandar.");
    }
    return valor;
}

int leerEntero(const string& prompt) {
    while (true) {
        const string txt = leerLinea(prompt);
        istringstream iss(txt);
        int val = 0;
        char extra = '\0';
        if ((iss >> val) && !(iss >> extra)) {
            return val;
        }
        cout << "  Valor invalido. Ingrese un numero entero.\n";
    }
}

double leerDouble(const string& prompt) {
    while (true) {
        const string txt = leerLinea(prompt);
        istringstream iss(txt);
        double val = 0.0;
        char extra = '\0';
        if ((iss >> val) && !(iss >> extra) && val > 0.0) {
            return val;
        }
        cout << "  Valor invalido. Ingrese un monto mayor que cero.\n";
    }
}

bool leerSiNo(const string& prompt) {
    const string r = leerLinea(prompt + " (s/n): ");
    return !r.empty() && (r[0] == 's' || r[0] == 'S');
}

OpcionesTarifa pedirOpcionesTarifa() {
    OpcionesTarifa op;
    cout << "Tipo de seguro:\n"
              << "  1. Particular (0%)\n"
              << "  2. Seguro privado (20%)\n"
              << "  3. SIS (50%)\n";
    const int s = leerEntero("Seleccione seguro (1-3): ");
    if (s == 1) op.seguro = TipoSeguro::Particular;
    else if (s == 2) op.seguro = TipoSeguro::SeguroPrivado;
    else if (s == 3) op.seguro = TipoSeguro::Sis;
    else throw invalid_argument("Opcion de seguro fuera de rango.");

    op.descuentoAdultoMayor = leerSiNo("Aplicar descuento adulto mayor (-10%)?");
    op.recargoEmergencia = leerSiNo("Aplicar recargo emergencia (+15%)?");
    op.copagoLaboratorio = leerSiNo("Agregar copago laboratorio (+S/ 25.00)?");
    return op;
}

void imprimirConsultas(const vector<Consulta>& lista) {
    if (lista.empty()) {
        cout << "\nNo hay consultas registradas.\n";
        return;
    }
    cout << "\n" << left
              << setw(4) << "ID"
              << setw(20) << "PACIENTE"
              << setw(18) << "ESPECIALIDAD"
              << setw(22) << "SEGURO"
              << setw(12) << "ESTADO"
              << right << setw(10) << "FINAL" << "\n"
              << string(86, '-') << "\n";
    cout << fixed << setprecision(2);
    for (const auto& c : lista) {
        cout << left
                  << setw(4) << c.id
                  << setw(20) << c.pacienteNombre.substr(0, 19)
                  << setw(18) << c.especialidad.substr(0, 17)
                  << setw(22) << c.aseguradora.substr(0, 21)
                  << setw(12) << estadoConsultaATexto(c.estado)
                  << right << setw(10) << c.montoFinal << "\n";
    }
}

void imprimirPacientes(const vector<Paciente>& lista) {
    if (lista.empty()) {
        cout << "\nNo hay pacientes registrados.\n";
        return;
    }
    cout << "\n" << left
              << setw(4) << "ID"
              << setw(12) << "DNI"
              << setw(24) << "NOMBRE"
              << setw(13) << "NACIMIENTO"
              << setw(11) << "EDAD"
              << setw(15) << "TELEFONO" << "\n"
              << string(79, '-') << "\n";
    for (const auto& p : lista) {
        cout << left
                  << setw(4) << p.id
                  << setw(12) << p.dni
                  << setw(24) << p.nombre.substr(0, 23)
                  << setw(13) << p.fechaNacimiento
                  << setw(11) << ValidadorDatos::formatearEdad(p.fechaNacimiento)
                  << setw(15) << p.telefono << "\n";
    }
}

void imprimirMedicos(const vector<Medico>& lista) {
    cout << "\nMedicos disponibles:\n";
    for (const auto& m : lista) {
        cout << "  [" << m.id << "] " << m.nombre << " - " << m.especialidad << " (" << m.cmp << ")\n";
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    TipoPersistencia motor = TipoPersistencia::Sqlite;
    bool modoDemo = false;
    for (int i = 1; i < argc; ++i) {
        const string arg = argv[i];
        const string prefijo = "--storage=";
        if (arg == "--demo") {
            modoDemo = true;
        } else if (arg.rfind(prefijo, 0) == 0) {
            try {
                motor = RepositorioFactory::desdeTexto(arg.substr(prefijo.size()));
            } catch (const exception& ex) {
                cerr << ex.what() << "\n";
                return 1;
            }
        }
    }

    try {
        const fs::path carpeta = modoDemo ? (fs::path("data") / "demo") : "data";
        auto repo = RepositorioFactory::crear(motor, carpeta);
        auto real = make_shared<ClinicaController>(move(repo));
        if (modoDemo) {
            DemoDataSeeder::poblarSiEstaVacio(*real);
        }
        ClinicaControllerProxy proxy(real);

        while (proxy.requiereConfiguracionInicial()) {
            cout << "\n==============================================\n";
            cout << "   CONFIGURACION INICIAL - CREAR ADMINISTRADOR\n";
            cout << "==============================================\n";
            try {
                const string u = leerLinea("Usuario administrador: ");
                const string nom = leerLinea("Nombre completo: ");
                const string pass = leerLinea("Contraseña (mín. 8 caracteres, letras y números): ");
                proxy.configurarAdministradorInicial(u, nom, pass);
                cout << "Administrador inicial creado correctamente.\n";
            } catch (const exception& ex) {
                cout << "Error: " << ex.what() << "\n";
            }
        }

        bool aplicacionActiva = true;
        while (aplicacionActiva) {
            cout << "\n==============================================\n";
            cout << "         SISTEMA DE GESTION CLINICA\n";
            cout << "==============================================\n";

            while (!proxy.haySesionActiva()) {
                const string user = leerLinea("Usuario: ");
                const string pass = leerLinea("Contraseña: ");
                if (!proxy.iniciarSesion(user, pass)) {
                    cout << "Usuario o contraseña incorrectos. Intente nuevamente.\n";
                }
            }

            const auto& u = *proxy.usuarioActual();
            cout << "\nSesión iniciada: " << u.nombreCompleto << " - " << rolATexto(u.rol) << "\n";

            bool sesionActiva = true;
            while (sesionActiva) {
                cout << "\n--- MENÚ PRINCIPAL ---\n"
                          << "  1. Registrar paciente\n"
                          << "  2. Listar pacientes\n"
                          << "  3. Editar paciente\n"
                          << "  4. Registrar consulta\n"
                          << "  5. Listar consultas\n"
                          << "  6. Buscar consultas por paciente o DNI\n"
                          << "  7. Cambiar estado de consulta\n"
                          << "  8. Ver resumen de caja\n"
                          << "  9. Deshacer última operación\n";
                if (proxy.esAdministrador()) {
                    cout << " 10. Eliminar consulta\n"
                              << " 11. Eliminar paciente\n"
                              << " 12. Gestionar médicos (listar/registrar/editar/eliminar)\n"
                              << " 13. Exportar reporte HTML\n"
                              << " 14. Ver registro de auditoría\n";
                }
                cout << " 15. Cerrar sesión\n"
                          << "  0. Salir del sistema\n";

                const int op = leerEntero("Opción: ");
                try {
                    if (op == 0) {
                        sesionActiva = false;
                        aplicacionActiva = false;
                    } else if (op == 15) {
                        proxy.cerrarSesion();
                        cout << "Sesión cerrada correctamente.\n";
                        sesionActiva = false;
                    } else if (op == 1) {
                        const string dni = leerLinea("DNI de 8 dígitos: ");
                        const string nom = leerLinea("Nombre completo: ");
                        const string fnac = leerLinea("Fecha de nacimiento AAAA-MM-DD: ");
                        const string tel = leerLinea("Teléfono opcional, ej. +51 987654321: ");
                        const string cor = leerLinea("Correo electrónico opcional: ");
                        const auto p = proxy.registrarPaciente(dni, nom, fnac, tel, cor);
                        cout << "Paciente registrado con ID #" << p.id << ", "
                                  << ValidadorDatos::formatearEdad(p.fechaNacimiento) << ".\n";
                    } else if (op == 2) {
                        imprimirPacientes(proxy.listarPacientes());
                    } else if (op == 3) {
                        const auto lista = proxy.listarPacientes();
                        imprimirPacientes(lista);
                        const int pid = leerEntero("ID del paciente a editar: ");
                        bool hallado = false;
                        for (auto p : lista) {
                            if (p.id == pid) {
                                hallado = true;
                                cout << "Deje vacío y presione Enter para mantener el valor actual.\n";
                                if (proxy.esAdministrador()) {
                                    const string ndni = leerLinea("DNI [" + p.dni + "]: ");
                                    if (!ndni.empty()) p.dni = ndni;
                                }
                                const string nnom = leerLinea("Nombre [" + p.nombre + "]: ");
                                if (!nnom.empty()) p.nombre = nnom;
                                const string nfn = leerLinea("Nacimiento [" + p.fechaNacimiento + "]: ");
                                if (!nfn.empty()) p.fechaNacimiento = nfn;
                                const string ntel = leerLinea("Teléfono [" + p.telefono + "]: ");
                                if (!ntel.empty()) p.telefono = ntel;
                                const string ncor = leerLinea("Correo [" + p.correo + "]: ");
                                if (!ncor.empty()) p.correo = ncor;
                                proxy.actualizarPaciente(p);
                                cout << "Paciente actualizado correctamente.\n";
                                break;
                            }
                        }
                        if (!hallado) cout << "No se encontró el paciente.\n";
                    } else if (op == 4) {
                        imprimirPacientes(proxy.listarPacientes());
                        const int pid = leerEntero("ID del paciente: ");
                        imprimirMedicos(proxy.listarMedicos());
                        const int mid = leerEntero("ID del médico: ");
                        const double base = leerDouble("Tarifa base S/: ");
                        const auto tarifa = pedirOpcionesTarifa();
                        const string obs = leerLinea("Observaciones: ");
                        const auto c = proxy.registrarConsulta(pid, mid, base, tarifa, obs);
                        cout << "Consulta #" << c.id << " registrada. Total a pagar: S/ "
                                  << fixed << setprecision(2) << c.montoFinal << "\n";
                    } else if (op == 5) {
                        imprimirConsultas(proxy.listarConsultas());
                    } else if (op == 6) {
                        FiltroConsultas f;
                        f.textoPacienteODni = leerLinea("Nombre o DNI a buscar: ");
                        imprimirConsultas(proxy.filtrarConsultas(f));
                    } else if (op == 7) {
                        imprimirConsultas(proxy.listarConsultas());
                        const int cid = leerEntero("ID de consulta: ");
                        cout << "Nuevo estado (1=Programada, 2=Atendida, 3=Cancelada): ";
                        const int est = leerEntero("");
                        EstadoConsulta destino = EstadoConsulta::Programada;
                        if (est == 2) destino = EstadoConsulta::Atendida;
                        else if (est == 3) destino = EstadoConsulta::Cancelada;
                        proxy.cambiarEstadoConsulta(cid, destino);
                        cout << "Estado actualizado correctamente.\n";
                    } else if (op == 8) {
                        const auto r = proxy.obtenerResumenCaja();
                        cout << fixed << setprecision(2)
                                  << "\nResumen de caja:\n"
                                  << "  Total consultas: " << r.totalConsultas
                                  << ", Programadas: " << r.programadas
                                  << ", Atendidas: " << r.atendidas
                                  << ", Canceladas: " << r.canceladas << "\n"
                                  << "  Total facturado activo: S/ " << r.totalFacturado << "\n"
                                  << "  Total cobrado en atendidas: S/ " << r.totalAtendido << "\n";
                    } else if (op == 9) {
                        const string rev = proxy.deshacerUltimaOperacion();
                        cout << "Operación revertida: " << rev << "\n";
                    } else if (op == 10) {
                        const int cid = leerEntero("ID de consulta a eliminar: ");
                        if (proxy.eliminarConsulta(cid)) {
                            cout << "Consulta #" << cid << " eliminada.\n";
                        } else {
                            cout << "No se encontró la consulta.\n";
                        }
                    } else if (op == 11) {
                        imprimirPacientes(proxy.listarPacientes());
                        const int pid = leerEntero("ID de paciente a eliminar: ");
                        if (proxy.eliminarPaciente(pid)) {
                            cout << "Paciente #" << pid << " eliminado.\n";
                        } else {
                            cout << "No se encontró el paciente.\n";
                        }
                    } else if (op == 12) {
                        imprimirMedicos(proxy.listarMedicos());
                        cout << "  1. Registrar médico  2. Editar médico  3. Eliminar médico  0. Volver\n";
                        const int sub = leerEntero("Acción: ");
                        if (sub == 1) {
                            const string cmp = leerLinea("CMP: ");
                            const string nom = leerLinea("Nombre completo: ");
                            const string esp = leerLinea("Especialidad: ");
                            const auto m = proxy.registrarMedico(cmp, nom, esp);
                            cout << "Médico registrado con ID #" << m.id << ".\n";
                        } else if (sub == 2) {
                            const int mid = leerEntero("ID del médico a editar: ");
                            for (auto m : proxy.listarMedicos()) {
                                if (m.id == mid) {
                                    const string ncmp = leerLinea("CMP [" + m.cmp + "]: ");
                                    if (!ncmp.empty()) m.cmp = ncmp;
                                    const string nnom = leerLinea("Nombre [" + m.nombre + "]: ");
                                    if (!nnom.empty()) m.nombre = nnom;
                                    const string nesp = leerLinea("Especialidad [" + m.especialidad + "]: ");
                                    if (!nesp.empty()) m.especialidad = nesp;
                                    proxy.actualizarMedico(m);
                                    cout << "Médico actualizado correctamente.\n";
                                    break;
                                }
                            }
                        } else if (sub == 3) {
                            const int mid = leerEntero("ID del médico a eliminar: ");
                            if (proxy.eliminarMedico(mid)) {
                                cout << "Médico #" << mid << " eliminado.\n";
                            } else {
                                cout << "No se encontró el médico.\n";
                            }
                        }
                    } else if (op == 13) {
                        proxy.exportarReporteHtml("data/reporte_caja.html");
                        cout << "Reporte generado en data/reporte_caja.html\n";
                    } else if (op == 14) {
                        for (const auto& a : proxy.listarAuditoria()) {
                            cout << "  [" << a.fechaHora << "] " << a.usuario << " | "
                                      << a.accion << " | " << a.detalle << "\n";
                        }
                    } else {
                        cout << "Opción no válida.\n";
                    }
                } catch (const exception& ex) {
                    cout << "Error: " << ex.what() << "\n";
                }
            }
        }
    } catch (const exception& ex) {
        cerr << "Error fatal: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
