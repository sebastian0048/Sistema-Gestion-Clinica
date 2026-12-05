#pragma once

#include <algorithm>
#include <cctype>
#include <ctime>
#include <regex>
#include <stdexcept>
#include <string>

using namespace std;

class ValidadorDatos {
public:
    static bool esDniValido(const string& dni) {
        if (dni.size() != 8) {
            return false;
        }
        return all_of(dni.begin(), dni.end(),
                           [](unsigned char c) { return isdigit(c) != 0; });
    }

    // Acepta numeros de Peru (9 digitos iniciando en 9, o +51 seguido de 9 digitos)
    // y numeros internacionales en formato E.164 (+<prefijo> y 7 a 15 digitos en total).
    static bool esTelefonoValido(const string& telefono) {
        if (telefono.empty()) {
            return true;
        }
        string limpio;
        limpio.reserve(telefono.size());
        for (size_t i = 0; i < telefono.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(telefono[i]);
            if (isdigit(c)) {
                limpio.push_back(static_cast<char>(c));
            } else if (c == '+' && i == 0) {
                limpio.push_back('+');
            } else if (c == ' ' || c == '-') {
                continue;
            } else {
                return false;
            }
        }

        if (limpio.empty()) {
            return false;
        }

        if (limpio[0] == '+') {
            const string digitos = limpio.substr(1);
            if (digitos.size() < 7 || digitos.size() > 15) {
                return false;
            }
            if (digitos[0] == '0') {
                return false;
            }
            // Regla especifica para prefijo Peru (+51): 9 digitos de celular iniciando en 9 o 7-8 de fijo.
            if (digitos.rfind("51", 0) == 0) {
                const string local = digitos.substr(2);
                if (local.size() == 9 && local[0] == '9') {
                    return true;
                }
                if (local.size() >= 7 && local.size() <= 8) {
                    return true;
                }
                return false;
            }
            return true;
        }

        // Numero local sin prefijo (Peru: celular de 9 digitos iniciando en 9 o fijo de 7-9 digitos)
        if (limpio.size() == 9 && limpio[0] == '9') {
            return true;
        }
        return limpio.size() >= 7 && limpio.size() <= 9;
    }

    static bool esCorreoValido(const string& correo) {
        if (correo.empty()) {
            return true;
        }
        static const regex patron(
            R"(^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}$)");
        return regex_match(correo, patron);
    }

    static bool esBisiesto(int anio) noexcept {
        return (anio % 4 == 0 && anio % 100 != 0) || (anio % 400 == 0);
    }

    static bool parsearFechaIso(const string& fecha, int& anio, int& mes, int& dia) {
        if (fecha.size() != 10 || fecha[4] != '-' || fecha[7] != '-') {
            return false;
        }
        for (int i : {0, 1, 2, 3, 5, 6, 8, 9}) {
            if (!isdigit(static_cast<unsigned char>(fecha[i]))) {
                return false;
            }
        }
        anio = stoi(fecha.substr(0, 4));
        mes = stoi(fecha.substr(5, 2));
        dia = stoi(fecha.substr(8, 2));
        if (mes < 1 || mes > 12 || dia < 1) {
            return false;
        }
        static constexpr int diasMes[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        int maxDia = diasMes[mes - 1];
        if (mes == 2 && esBisiesto(anio)) {
            maxDia = 29;
        }
        return dia <= maxDia;
    }

    static tm fechaHoyLocal() {
        const time_t ahora = time(nullptr);
        const tm* info = localtime(&ahora);
        return info ? *info : tm{};
    }

    static bool esFechaNacimientoValida(const string& fecha) {
        int a = 0, m = 0, d = 0;
        if (!parsearFechaIso(fecha, a, m, d)) {
            return false;
        }
        const tm hoy = fechaHoyLocal();
        const int hoyA = hoy.tm_year + 1900;
        const int hoyM = hoy.tm_mon + 1;
        const int hoyD = hoy.tm_mday;
        if (a > hoyA || (a == hoyA && m > hoyM) || (a == hoyA && m == hoyM && d > hoyD)) {
            return false;  // Fecha futura
        }
        const int edad = calcularEdadAnios(fecha);
        return edad >= 0 && edad <= 125;
    }

    static int calcularEdadAnios(const string& fecha) {
        int a = 0, m = 0, d = 0;
        if (!parsearFechaIso(fecha, a, m, d)) {
            return -1;
        }
        const tm hoy = fechaHoyLocal();
        const int hoyA = hoy.tm_year + 1900;
        const int hoyM = hoy.tm_mon + 1;
        const int hoyD = hoy.tm_mday;
        int edad = hoyA - a;
        if (hoyM < m || (hoyM == m && hoyD < d)) {
            --edad;
        }
        return edad;
    }

    static string formatearEdad(const string& fecha) {
        const int anios = calcularEdadAnios(fecha);
        if (anios < 0) {
            return "Sin dato";
        }
        if (anios == 0) {
            int a = 0, m = 0, d = 0;
            parsearFechaIso(fecha, a, m, d);
            const tm hoy = fechaHoyLocal();
            int meses = (hoy.tm_year + 1900 - a) * 12 + (hoy.tm_mon + 1 - m);
            if (hoy.tm_mday < d) --meses;
            if (meses <= 0) return "Recién nacido";
            return to_string(meses) + (meses == 1 ? " mes" : " meses");
        }
        return to_string(anios) + (anios == 1 ? " año" : " años");
    }

    // Username: 3 a 32 caracteres, solo letras, digitos, guion bajo, punto o guion (sin espacios)
    static bool esUsernameValido(const string& username) {
        static const regex patron(R"(^[A-Za-z0-9._-]{3,32}$)");
        return regex_match(username, patron);
    }

    // CMP: formato CMP-12345 (4 a 6 digitos) o 4 a 6 digitos puros
    static bool esCmpValido(const string& cmp) {
        static const regex patron(R"(^(CMP-)?[0-9]{4,6}$)");
        return regex_match(cmp, patron);
    }

    // Contrasena segura: minimo 8 caracteres, al menos una letra y un numero
    static bool esPasswordFuerte(const string& password) {
        if (password.size() < 8) {
            return false;
        }
        bool tieneLetra = false;
        bool tieneDigito = false;
        for (const unsigned char c : password) {
            if (isalpha(c)) tieneLetra = true;
            if (isdigit(c)) tieneDigito = true;
        }
        return tieneLetra && tieneDigito;
    }

    // Proteccion contra CSV Formula Injection al abrir reportes en Excel/Calc
    static string sanitizarCeldaCsv(const string& valor) {
        if (valor.empty()) {
            return valor;
        }
        const char primero = valor[0];
        if (primero == '=' || primero == '@' || primero == '\t' || primero == '\r') {
            return "'" + valor;
        }
        if ((primero == '+' || primero == '-') && valor.size() > 1 &&
            !isdigit(static_cast<unsigned char>(valor[1]))) {
            return "'" + valor;
        }
        return valor;
    }

    // Normaliza texto UTF-8 en espanol a minusculas sin tildes (solo para busquedas; no altera lo mostrado).
    static string normalizarParaBusqueda(const string& texto) {
        string out;
        out.reserve(texto.size());
        for (size_t i = 0; i < texto.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(texto[i]);
            if (c == 0xC3 && i + 1 < texto.size()) {
                const unsigned char next = static_cast<unsigned char>(texto[i + 1]);
                char reemplazo = '\0';
                switch (next) {
                    case 0xA1: case 0x81: case 0xA0: case 0x80: case 0xA4: case 0x84: reemplazo = 'a'; break;
                    case 0xA9: case 0x89: case 0xA8: case 0x88: case 0xAB: case 0x8B: reemplazo = 'e'; break;
                    case 0xAD: case 0x8D: case 0xAC: case 0x8C: case 0xAF: case 0x8F: reemplazo = 'i'; break;
                    case 0xB3: case 0x93: case 0xB2: case 0x92: case 0xB6: case 0x96: reemplazo = 'o'; break;
                    case 0xBA: case 0x9A: case 0xB9: case 0x99: case 0xBC: case 0x9C: reemplazo = 'u'; break;
                    case 0xB1: case 0x91: reemplazo = 'n'; break;
                    default: break;
                }
                if (reemplazo != '\0') {
                    out.push_back(reemplazo);
                    ++i;
                    continue;
                }
            }
            out.push_back(static_cast<char>(tolower(c)));
        }
        return out;
    }

    static bool contieneNormalizado(const string& texto, const string& patron) {
        if (patron.empty()) return true;
        return normalizarParaBusqueda(texto).find(normalizarParaBusqueda(patron)) != string::npos;
    }
};
