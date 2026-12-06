-- Esquema relacional para el Sistema de Gestion Clinica (SQLite 3)
PRAGMA foreign_keys = ON;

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
CREATE INDEX IF NOT EXISTS idx_auditoria_fecha ON auditoria(fecha_hora);
