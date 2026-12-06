#pragma once

#include "controller/ClinicaController.hpp"
#include "validation/ValidadorDatos.hpp"

#include <string>
#include <unordered_set>
#include <vector>

using namespace std;

// Sembrador idempotente de datos de demostracion: 100 medicos, 100 pacientes,
// 100 consultas realistas y 10 usuarios (solo con --demo en data/demo/).
class DemoDataSeeder {
public:
    static void poblarSiEstaVacio(ClinicaController& ctrl) {
        if (!ctrl.listarPacientes().empty() || !ctrl.listarConsultas().empty()) {
            return;
        }

        if (ctrl.requiereConfiguracionInicial()) {
            ctrl.configurarAdministradorInicial("admin", "Administrador General", "admin123");
            ctrl.establecerUsuarioActivo("admin");
            ctrl.registrarUsuario("recepcion", "Recepción Clínica", "recep123", RolUsuario::Recepcionista);
        }

        ctrl.establecerUsuarioActivo("admin");

        // Tamanos coprimos (25, 29, 31) => mas de 44 000 combinaciones sin repetir
        const vector<string> nombresM = {
            "Carlos", "Luis", "Diego", "Jorge", "Sebastián",
            "Andrés", "Miguel", "Ricardo", "Fernando", "Mateo",
            "Gabriel", "Alejandro", "Javier", "Daniel", "Eduardo",
            "Héctor", "Raúl", "Oscar", "Martín", "Renato",
            "Bruno", "Rodrigo", "Arturo", "César", "Gustavo"
        };
        const vector<string> nombresF = {
            "María", "Valeria", "Lucía", "Carmen", "Rosa",
            "Sofía", "Andrea", "Patricia", "Elena", "Claudia",
            "Camila", "Gabriela", "Paula", "Daniela", "Natalia",
            "Verónica", "Silvia", "Beatriz", "Mariana", "Adriana",
            "Fiorella", "Jimena", "Ximena", "Carolina", "Lorena"
        };
        const vector<string> apellidos1 = {
            "Quispe", "Herrera", "Flores", "Delgado", "Ramos",
            "Mendoza", "Paredes", "Huamán", "Castro", "Núñez",
            "Salazar", "Romero", "Vargas", "Morales", "Gutiérrez",
            "Navarro", "Rojas", "Castillo", "Torres", "Choque",
            "Benítez", "Pacheco", "Cabrera", "Palomino", "Guerrero",
            "Miranda", "Montoya", "Sánchez", "Ríos"
        };
        const vector<string> apellidos2 = {
            "Gómez", "Mamani", "Soto", "Cruz", "Vera",
            "Paz", "Salas", "Vega", "Díaz", "Ortega",
            "Medina", "Aguilar", "Silva", "Campos", "Reyes",
            "León", "Cárdenas", "Chávez", "Espinoza", "Lozano",
            "Acosta", "Alvarado", "Bautista", "Córdova", "Fuentes",
            "Ibarra", "Peña", "Quintero", "Tapia", "Valdivia", "Zamora"
        };
        const vector<string> especialidades = {
            "Cardiología", "Medicina General", "Pediatría", "Traumatología",
            "Dermatología", "Ginecología", "Neurología", "Oftalmología",
            "Otorrinolaringología", "Endocrinología", "Gastroenterología", "Neumología"
        };
        const vector<string> motivos = {
            "Control anual preventivo",
            "Evaluación de presión arterial",
            "Chequeo general y análisis de laboratorio",
            "Dolor lumbar persistente",
            "Control pediátrico de crecimiento",
            "Alergia cutánea estacional",
            "Seguimiento de tratamiento ambulatorio",
            "Migraña recurrente y evaluación neurológica",
            "Medición de agudeza visual",
            "Congestión nasal y sinusitis",
            "Control de glucosa trimestral",
            "Malestar digestivo y gastritis leve",
            "Tos persistente y evaluación respiratoria",
            "Esguince leve de tobillo",
            "Certificado médico ocupacional"
        };

        auto generarNombreUnico = [&](int indice,
                                      bool esMujer,
                                      unordered_set<string>& usados,
                                      string& nomOut,
                                      string& ap1Out) {
            int paso = 0;
            while (true) {
                const int k = indice + paso * 101;
                const auto& listaNom = esMujer ? nombresF : nombresM;
                nomOut = listaNom[static_cast<size_t>(k) % listaNom.size()];
                ap1Out = apellidos1[static_cast<size_t>(k) % apellidos1.size()];
                const string& ap2 = apellidos2[static_cast<size_t>(k) % apellidos2.size()];
                if (ap1Out == ap2) {
                    ++paso;
                    continue;
                }
                const string completo = nomOut + " " + ap1Out + " " + ap2;
                if (usados.insert(completo).second) {
                    return completo;
                }
                ++paso;
            }
        };

        auto soloLetras = [](const string& texto) {
            const string norm = ValidadorDatos::normalizarParaBusqueda(texto);
            string res;
            for (const char c : norm) {
                if (c >= 'a' && c <= 'z') res.push_back(c);
            }
            return res;
        };

        // 1. Completar hasta 100 medicos reales con nombres 100% unicos
        unordered_set<string> nombresMedicosUsados;
        for (const auto& m : ctrl.listarMedicos()) {
            nombresMedicosUsados.insert(m.nombre);
        }

        int medicosActuales = static_cast<int>(ctrl.listarMedicos().size());
        for (int i = 0; medicosActuales < 100; ++i) {
            const bool esMujer = (i % 2 == 0);
            string nom, ap1;
            const string base = generarNombreUnico(i, esMujer, nombresMedicosUsados, nom, ap1);
            const string nombreCompleto = string(esMujer ? "Dra. " : "Dr. ") + base;
            const string cmp = "CMP-" + to_string(65000 + i * 17);
            const string& esp = especialidades[static_cast<size_t>(i) % especialidades.size()];
            try {
                ctrl.registrarMedico(cmp, nombreCompleto, esp);
                ++medicosActuales;
            } catch (...) {}
        }

        const auto medicos = ctrl.listarMedicos();
        vector<int> medicosPediatria;
        vector<int> medicosAdultos;
        for (const auto& m : medicos) {
            if (ValidadorDatos::contieneNormalizado(m.especialidad, "pediatr")) {
                medicosPediatria.push_back(m.id);
            } else {
                medicosAdultos.push_back(m.id);
            }
        }

        // 2. Registrar 100 pacientes reales con nombres 100% unicos
        const vector<string> dominios = {"clinica.pe", "correo.com", "gmail.com", "outlook.com", "unsa.pe"};
        const vector<string> prefijosExt = {"+1 555 ", "+34 612 ", "+54 911 ", "+56 982 ", "+57 310 "};
        unordered_set<string> nombresPacientesUsados;

        vector<int> pacientesMenores;
        vector<int> pacientesAdultos;
        vector<int> pacientesMayores;

        for (int i = 0; i < 100; ++i) {
            const bool esMujer = (i % 2 == 1);
            string nom, ap1;
            const string nombreCompleto = generarNombreUnico(i + 200, esMujer, nombresPacientesUsados, nom, ap1);
            const string dni = to_string(70100001 + i * 137);

            int anio = 1990;
            if (i < 15) {
                anio = 2011 + (i % 12);
            } else if (i < 80) {
                anio = 1969 + ((i - 15) % 36);
            } else {
                anio = 1948 + ((i - 80) % 16);
            }
            const int mes = 1 + (i % 12);
            const int dia = 1 + ((i * 5) % 28);
            const string fnac = to_string(anio) + "-" +
                                (mes < 10 ? "0" : "") + to_string(mes) + "-" +
                                (dia < 10 ? "0" : "") + to_string(dia);

            string tel;
            if (i % 10 == 0) {
                tel = "";
            } else if (i % 7 == 0) {
                tel = prefijosExt[static_cast<size_t>(i) % prefijosExt.size()] + to_string(100000 + i * 431);
            } else if (i % 3 == 0) {
                tel = "+51 9" + to_string(10000000 + i * 712341);
            } else {
                tel = "9" + to_string(20000000 + i * 654321);
            }

            string correo;
            if (i % 8 != 0) {
                correo = soloLetras(nom) + "." + soloLetras(ap1) + "@" +
                         dominios[static_cast<size_t>(i) % dominios.size()];
            }

            const auto pac = ctrl.registrarPaciente(dni, nombreCompleto, fnac, tel, correo);
            if (i < 15) {
                pacientesMenores.push_back(pac.id);
            } else if (i < 80) {
                pacientesAdultos.push_back(pac.id);
            } else {
                pacientesMayores.push_back(pac.id);
            }
        }

        // 3. Registrar 100 consultas realistas respetando Pediatria < 18
        const vector<double> tarifasBase = {80.0, 95.0, 100.0, 115.0, 120.0, 135.0, 150.0, 175.0, 200.0};
        for (int i = 0; i < 100; ++i) {
            int pacId = 0;
            int medId = 0;
            bool esMayor = false;

            if (i < 18 && !medicosPediatria.empty() && !pacientesMenores.empty()) {
                pacId = pacientesMenores[static_cast<size_t>(i) % pacientesMenores.size()];
                medId = medicosPediatria[static_cast<size_t>(i) % medicosPediatria.size()];
            } else if (i < 42 && !pacientesMayores.empty()) {
                pacId = pacientesMayores[static_cast<size_t>(i - 18) % pacientesMayores.size()];
                medId = medicosAdultos[static_cast<size_t>(i) % medicosAdultos.size()];
                esMayor = true;
            } else {
                pacId = pacientesAdultos[static_cast<size_t>(i) % pacientesAdultos.size()];
                medId = medicosAdultos[static_cast<size_t>(i) % medicosAdultos.size()];
            }

            OpcionesTarifa tarifa;
            if (i % 3 == 0) tarifa.seguro = TipoSeguro::Particular;
            else if (i % 3 == 1) tarifa.seguro = TipoSeguro::SeguroPrivado;
            else tarifa.seguro = TipoSeguro::Sis;

            tarifa.descuentoAdultoMayor = esMayor;
            tarifa.recargoEmergencia = (i % 5 == 0);
            tarifa.copagoLaboratorio = (i % 4 == 0);

            const double base = tarifasBase[static_cast<size_t>(i) % tarifasBase.size()];
            const string& obs = motivos[static_cast<size_t>(i) % motivos.size()];

            const auto c = ctrl.registrarConsulta(pacId, medId, base, tarifa, obs);
            if (i % 10 < 5) {
                ctrl.cambiarEstadoConsulta(c.id, EstadoConsulta::Atendida);
            } else if (i % 10 >= 8) {
                ctrl.cambiarEstadoConsulta(c.id, EstadoConsulta::Cancelada);
            }
        }

        // 4. Completar hasta 10 usuarios reales (incluyendo 2 inactivos)
        struct SeedUser {
            const char* user;
            const char* nombre;
            const char* pass;
            RolUsuario rol;
            bool activo;
        };
        const vector<SeedUser> extraUsers = {
            {"cquispe", "Claudia Quispe Salas", "Clinica2026", RolUsuario::Recepcionista, true},
            {"cvega", "Carlos Alberto Vega", "Admin2026", RolUsuario::Administrador, true},
            {"mparedes", "Mariana Paredes Gómez", "Recep2026", RolUsuario::Recepcionista, true},
            {"jcastro", "Javier Castro León", "Recep2026", RolUsuario::Recepcionista, true},
            {"dromero", "Daniela Romero Cruz", "Admin2026", RolUsuario::Administrador, true},
            {"rnavarro", "Renato Navarro Díaz", "Recep2026", RolUsuario::Recepcionista, true},
            {"soporte1", "Silvia Ortega Medina", "Sopor2026", RolUsuario::Recepcionista, false},
            {"soporte2", "Héctor Aguilar Reyes", "Sopor2026", RolUsuario::Recepcionista, false}
        };
        for (const auto& su : extraUsers) {
            try {
                const auto u = ctrl.registrarUsuario(su.user, su.nombre, su.pass, su.rol);
                if (!su.activo) {
                    ctrl.cambiarEstadoUsuario(u.id, false);
                }
            } catch (...) {}
        }

        ctrl.limpiarHistorialComandos();
        ctrl.establecerUsuarioActivo("sistema");
    }
};
