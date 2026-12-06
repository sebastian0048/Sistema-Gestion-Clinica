#pragma once

#include "storage/CsvClinicaRepository.hpp"
#include "storage/IClinicaRepository.hpp"
#include "storage/SqliteClinicaRepository.hpp"

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

using namespace std;
namespace fs = filesystem;

enum class TipoPersistencia {
    Sqlite,
    Csv
};

// Patron Factory Method: desacopla la eleccion del motor de persistencia del resto del sistema.
class RepositorioFactory {
public:
    static unique_ptr<IClinicaRepository> crear(TipoPersistencia tipo,
                                                     const fs::path& directorioBase = "data") {
        switch (tipo) {
            case TipoPersistencia::Sqlite:
                return make_unique<SqliteClinicaRepository>(directorioBase / "clinica.db");
            case TipoPersistencia::Csv:
                return make_unique<CsvClinicaRepository>(directorioBase);
        }
        throw invalid_argument("Tipo de persistencia no soportado.");
    }

    static TipoPersistencia desdeTexto(const string& valor) {
        if (valor == "sqlite" || valor == "SQLite" || valor == "sqlite3") {
            return TipoPersistencia::Sqlite;
        }
        if (valor == "csv" || valor == "CSV") {
            return TipoPersistencia::Csv;
        }
        throw invalid_argument("Motor de persistencia no reconocido: " + valor + " (use sqlite o csv).");
    }
};
